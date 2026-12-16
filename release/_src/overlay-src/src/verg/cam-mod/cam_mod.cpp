#include "cam_mod.h"
#include "esp-cache/esp_cache.h"
#include "esp-cam-get/esp_cam_get.h"
#include "gui/state/state.h"
#include "offsets-load/offsets_load.h"
#include "driver-read/driver_read.h"
#include "driver-write/driver_write.h"
#include <Windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void boot_crumb_c(const char* msg);
extern "C" uint64_t game_unity_entry_addr(void);

std::atomic<int>   g_fov_on{ 0 };
std::atomic<int>   g_fov_key{ 0 };
std::atomic<int>   g_fov_mode{ 0 };
std::atomic<int>   g_fov_val{ 90 };
std::atomic<int>   g_fov_active{ 0 };

std::atomic<int>   g_fc_on{ 0 };
std::atomic<int>   g_fc_key{ VK_F3 };
std::atomic<int>   g_fc_mode{ 0 };
std::atomic<float> g_fc_speed{ 12.f };
std::atomic<int>   g_fc_active{ 0 };

std::atomic<int>   g_map_esp_on{ 1 };

namespace {

constexpr std::uintptr_t OFF_BRAIN_UPDMETHOD = 0x30; /* CinemachineBrain.m_UpdateMethod */
constexpr std::uintptr_t OFF_BRAIN_OVERRIDETGT = 0x58; /* CinemachineBrain.m_TargetOverride */
constexpr std::uintptr_t OFF_BRAIN_PREV_CAM = 0xA0; /* CinemachineBrain.mActiveCameraPreviousFrame */
constexpr std::uintptr_t OFF_BRAIN_PREV_GO  = 0xA8; /* CinemachineBrain.mActiveCameraPreviousFrameGameObject */
constexpr std::uintptr_t OFF_VCAM_LENS_FOV  = 0xB8; /* CinemachineVirtualCamera.m_Lens.FieldOfView */
constexpr std::uintptr_t OFF_MIX_LIST       = 0xA8; /* MixingCamera._cameras (List<CinemachineVirtualCameraBase>) */
constexpr std::uintptr_t OFF_CMMIX_ARR      = 0x1C8;/* CinemachineMixingCamera.m_ChildCameras */

constexpr std::uintptr_t OFF_BM_MAP_DLG     = 0x1D8;/* BattleModel.<MapDialogModel>k__BackingField */
constexpr std::uintptr_t OFF_BM_MAP_CFG     = 0x1E8;/* BattleModel.<MapConfigModel>k__BackingField */
constexpr std::uintptr_t OFF_DLG_STATE      = 0x10; /* ScreenModel.<ScreenState>k__BackingField */
constexpr std::uintptr_t OFF_CFG_DLG        = 0x10; /* MapConfigModel._mapDialogModel */
constexpr std::uintptr_t OFF_CFG_FULLSCREEN = 0x18; /* MapConfigModel.FullScreen */
constexpr std::uintptr_t OFF_VAR_POS        = 0x10; /* MapConfigVariance.Position (vec2), Rotation (+0x18), CameraSize (+0x1C) */

struct MapSeqBuf {
    std::atomic<uint32_t> seq{ 0 };
    cam_map_state         st{};
};
MapSeqBuf g_map_pub{};

void map_pub_write(const cam_map_state& s)
{
    uint32_t v = g_map_pub.seq.load(std::memory_order_relaxed);
    g_map_pub.seq.store(v + 1, std::memory_order_release);
    std::atomic_thread_fence(std::memory_order_release);
    g_map_pub.st = s;
    g_map_pub.seq.store(v + 2, std::memory_order_release);
}

inline bool valid_ptr(std::uintptr_t p) { return p > 0x10000 && p < 0x00007FFFFFFFFFFFULL; }

inline std::uintptr_t rdu(std::uintptr_t a)
{
    std::uintptr_t v = 0;
    if (!valid_ptr(a) || !driver_read(a, &v, sizeof v))
        return 0;
    return v;
}

inline int rdi(std::uintptr_t a, bool* ok = nullptr)
{
    int v = 0;
    bool res = valid_ptr(a) && driver_read(a, &v, sizeof v);
    if (ok) *ok = res;
    return res ? v : 0;
}

inline bool rdf(std::uintptr_t a, float& out)
{
    return valid_ptr(a) && driver_read(a, &out, sizeof out) && std::isfinite(out);
}

bool read_class_name(std::uintptr_t obj, std::uintptr_t& klass_out, char* name_out, std::size_t cap)
{
    klass_out = 0;
    name_out[0] = 0;
    std::uintptr_t k = rdu(obj);
    if (!valid_ptr(k))
        return false;
    std::uintptr_t np = rdu(k + 0x10);
    if (!valid_ptr(np) || !driver_read(np, name_out, cap - 1))
        return false;
    name_out[cap - 1] = 0;
    klass_out = k;
    return name_out[0] != 0;
}

std::uintptr_t first_active_brain()
{
    std::uintptr_t ga = g_ga.load();
    if (!valid_ptr(ga) || !off::cmcore_ti)
        return 0;
    std::uintptr_t klass = rdu(ga + off::cmcore_ti);
    std::uintptr_t statics = klass ? rdu(klass + off::il2_statics) : 0;
    std::uintptr_t inst = statics ? rdu(statics + off::cmcore_inst) : 0;
    std::uintptr_t list = inst ? rdu(inst + off::cmcore_brains) : 0;
    if (!valid_ptr(list))
        return 0;
    std::uintptr_t items = rdu(list + off::list_items);
    int cnt = rdi(list + off::list_size);
    if (!valid_ptr(items) || cnt <= 0 || cnt > 16)
        return 0;
    return rdu(items + off::arr_data);
}

int all_active_brains(std::uintptr_t out[16])
{
    std::uintptr_t ga = g_ga.load();
    if (!valid_ptr(ga) || !off::cmcore_ti)
        return 0;
    std::uintptr_t klass = rdu(ga + off::cmcore_ti);
    std::uintptr_t statics = klass ? rdu(klass + off::il2_statics) : 0;
    std::uintptr_t inst = statics ? rdu(statics + off::cmcore_inst) : 0;
    std::uintptr_t list = inst ? rdu(inst + off::cmcore_brains) : 0;
    if (!valid_ptr(list))
        return 0;
    std::uintptr_t items = rdu(list + off::list_items);
    int cnt = rdi(list + off::list_size);
    if (!valid_ptr(items) || cnt <= 0)
        return 0;
    if (cnt > 16) cnt = 16;
    int n = 0;
    for (int i = 0; i < cnt; i++) {
        std::uintptr_t b = rdu(items + off::arr_data + (std::uintptr_t)i * 8);
        if (valid_ptr(b))
            out[n++] = b;
    }
    return n;
}

/* ---- Keybind edge + mode evaluation ---- */
struct KeyState {
    bool toggled = false;
    bool prev_down = false;

    /* mode: 0 = Always (when enabled), 1 = Toggle (needs key), 2 = Hold (needs key) */
    bool evaluate(int enabled, int key, int mode, bool unbound_means_on)
    {
        if (!enabled) {
            toggled = false;
            prev_down = false;
            return false;
        }
        if (mode == 0)
            return true;
        if (key <= 0 || key >= 256) {
            prev_down = false;
            if (!unbound_means_on)
                toggled = false;
            return unbound_means_on;
        }
        bool down = !menu_on && (GetAsyncKeyState(key) & 0x8000) != 0;
        if (mode == 2) {
            prev_down = down;
            return down;
        }
        if (down && !prev_down)
            toggled = !toggled;
        prev_down = down;
        return toggled;
    }

    void reset() { toggled = false; prev_down = false; }
};

/* ---- FOV cache & apply/restore ---- */
struct FovSlot {
    std::uintptr_t obj;
    std::uintptr_t klass;
    float          orig;
};

struct FovState {
    FovSlot slots[32]{};
    int     n = 0;
    float   fallback_orig = 60.f;

    void apply_one(std::uintptr_t vcam, std::uintptr_t klass, float fov)
    {
        if (!valid_ptr(vcam) || !valid_ptr(klass))
            return;
        int idx = -1;
        for (int i = 0; i < n; i++) {
            if (slots[i].obj == vcam && slots[i].klass == klass) {
                idx = i;
                break;
            }
        }
        if (idx < 0) {
            float cur = 0.f;
            if (!rdf(vcam + OFF_VCAM_LENS_FOV, cur) || cur < 5.f || cur > 170.f)
                return;
            if (fallback_orig >= 30.f && fallback_orig <= 120.f && std::fabs(cur - fov) < 0.25f)
                cur = fallback_orig;
            if (n < 32) {
                idx = n++;
                slots[idx] = { vcam, klass, cur };
            } else {
                return;
            }
        }
        driver_write(vcam + OFF_VCAM_LENS_FOV, &fov, sizeof fov);
    }

    void apply_cam_obj(std::uintptr_t cam, float fov)
    {
        if (!valid_ptr(cam))
            return;
        std::uintptr_t k = 0;
        char cname[64]{};
        if (!read_class_name(cam, k, cname, sizeof cname))
            return;
        if (std::strcmp(cname, "CinemachineVirtualCamera") == 0) {
            apply_one(cam, k, fov);
        } else if (std::strcmp(cname, "MixingCamera") == 0) {
            std::uintptr_t list = rdu(cam + OFF_MIX_LIST);
            std::uintptr_t items = list ? rdu(list + off::list_items) : 0;
            int cnt = list ? rdi(list + off::list_size) : 0;
            if (valid_ptr(items) && cnt > 0 && cnt <= 32) {
                for (int i = 0; i < cnt; i++) {
                    std::uintptr_t ch = rdu(items + off::arr_data + (std::uintptr_t)i * 8);
                    std::uintptr_t ck = 0;
                    char cn[64]{};
                    if (valid_ptr(ch) && read_class_name(ch, ck, cn, sizeof cn)
                        && std::strcmp(cn, "CinemachineVirtualCamera") == 0)
                        apply_one(ch, ck, fov);
                }
            }
        } else if (std::strcmp(cname, "CinemachineMixingCamera") == 0) {
            std::uintptr_t arr = rdu(cam + OFF_CMMIX_ARR);
            int cnt = arr ? rdi(arr + 0x18) : 0;
            if (valid_ptr(arr) && cnt > 0 && cnt <= 32) {
                for (int i = 0; i < cnt; i++) {
                    std::uintptr_t ch = rdu(arr + off::arr_data + (std::uintptr_t)i * 8);
                    std::uintptr_t ck = 0;
                    char cn[64]{};
                    if (valid_ptr(ch) && read_class_name(ch, ck, cn, sizeof cn)
                        && std::strcmp(cn, "CinemachineVirtualCamera") == 0)
                        apply_one(ch, ck, fov);
                }
            }
        }
    }

    void tick_apply(std::uintptr_t brain, float fov)
    {
        if (!valid_ptr(brain))
            return;
        std::uintptr_t vcam = rdu(brain + OFF_BRAIN_PREV_CAM);
        if (valid_ptr(vcam))
            apply_cam_obj(vcam, fov);
    }

    void apply_mixing_updater(std::uintptr_t upd, float fov)
    {
        if (!valid_ptr(upd))
            return;
        std::uintptr_t mbu = rdu(upd + 0x100); /* BattleEntitiesUpdater._mixingCameraBlendUpdater */
        if (!valid_ptr(mbu))
            return;
        std::uintptr_t mc = rdu(mbu + 0x10);
        if (valid_ptr(mc))
            apply_cam_obj(mc, fov);
        std::uintptr_t tc = rdu(mbu + 0x60);
        if (valid_ptr(tc))
            apply_cam_obj(tc, fov);
    }

    void apply_battle_screen_view(std::uintptr_t view, float fov)
    {
        if (!valid_ptr(view))
            return;
        static const std::uintptr_t cam_offs[9] = { 0xD0, 0xE0, 0xE8, 0xF0, 0xF8, 0x100, 0x108, 0x110, 0x118 };
        for (int i = 0; i < 9; i++) {
            std::uintptr_t ch = rdu(view + cam_offs[i]);
            if (valid_ptr(ch))
                apply_cam_obj(ch, fov);
        }
    }

    void restore_all()
    {
        for (int i = 0; i < n; i++) {
            if (valid_ptr(slots[i].obj) && rdu(slots[i].obj) == slots[i].klass)
                driver_write(slots[i].obj + OFF_VCAM_LENS_FOV, &slots[i].orig, sizeof(float));
        }
        n = 0;
    }
};

/* ---- Quaternion / Transform math ---- */
struct Quat { float x, y, z, w; };
struct TrsEntry {
    float pos[4];
    Quat  rot;
    float scale[4];
};

Quat q_mul(Quat a, Quat b)
{
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
    };
}

Quat q_conj(Quat q) { return { -q.x, -q.y, -q.z, q.w }; }

Quat q_norm(Quat q)
{
    float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (n < 1e-5f) return { 0.f, 0.f, 0.f, 1.f };
    return { q.x / n, q.y / n, q.z / n, q.w / n };
}

void q_rotate(Quat q, const float v[3], float out[3])
{
    float tx = 2.f * (q.y * v[2] - q.z * v[1]);
    float ty = 2.f * (q.z * v[0] - q.x * v[2]);
    float tz = 2.f * (q.x * v[1] - q.y * v[0]);
    out[0] = v[0] + q.w * tx + (q.y * tz - q.z * ty);
    out[1] = v[1] + q.w * ty + (q.z * tx - q.x * tz);
    out[2] = v[2] + q.w * tz + (q.x * ty - q.y * tx);
}

void q_basis(Quat q, float fwd[3], float right[3])
{
    static constexpr float z[3] = { 0.f, 0.f, 1.f };
    static constexpr float x[3] = { 1.f, 0.f, 0.f };
    q_rotate(q, z, fwd);
    q_rotate(q, x, right);
}

Quat q_from_yaw_pitch(float yaw, float pitch)
{
    float cy = std::cos(yaw * 0.5f), sy = std::sin(yaw * 0.5f);
    float cp = std::cos(pitch * 0.5f), sp = std::sin(pitch * 0.5f);
    return q_norm({ cy * sp, sy * cp, -sy * sp, cy * cp });
}

bool go_to_tr_idx(std::uintptr_t go_managed, std::uintptr_t& hier_out, int& idx_out)
{
    hier_out = 0; idx_out = -1;
    std::uintptr_t go_nat = rdu(go_managed + off::cached_ptr);
    if (!valid_ptr(go_nat))
        return false;
    int cnt = rdi(go_nat + 0x30);
    std::uintptr_t comps = rdu(go_nat + 0x20);
    if (!valid_ptr(comps) || cnt <= 0 || cnt > 256)
        return false;
    std::uintptr_t tr_nat = rdu(comps + 8);
    std::uintptr_t hier = tr_nat ? rdu(tr_nat + off::tr_hier) : 0;
    int idx = tr_nat ? rdi(tr_nat + off::tr_hier + 8) : -1;
    std::uintptr_t ptrs = hier ? rdu(hier + off::hier_ptrs) : 0;
    int hcnt = hier ? rdi(hier + off::hier_cnt) : 0;
    if (!valid_ptr(hier) || !valid_ptr(ptrs) || idx < 0 || idx >= hcnt || hcnt > 65536)
        return false;
    if (rdu(ptrs + (std::uintptr_t)idx * 8) != tr_nat)
        return false;
    hier_out = hier;
    idx_out = idx;
    return true;
}

bool comp_nat_to_tr_idx(std::uintptr_t comp_nat, std::uintptr_t& hier_out, int& idx_out, std::uintptr_t& tr_nat_out)
{
    hier_out = 0; idx_out = -1; tr_nat_out = 0;
    if (!valid_ptr(comp_nat))
        return false;
    auto check_tr = [&](std::uintptr_t tr_nat) -> bool {
        if (!valid_ptr(tr_nat))
            return false;
        std::uintptr_t hier = rdu(tr_nat + off::tr_hier);
        int idx = rdi(tr_nat + off::tr_hier + 8);
        std::uintptr_t list = hier ? rdu(hier + off::hier_list) : 0;
        std::uintptr_t par  = hier ? rdu(hier + off::hier_list + 8) : 0;
        std::uintptr_t cntp = hier ? rdu(hier + off::hier_cnt) : 0;
        int hcnt = cntp ? rdi(cntp) : 0;
        if (!valid_ptr(hier) || !valid_ptr(list) || !valid_ptr(par) || idx < 0 || idx >= hcnt || hcnt > 65536)
            return false;
        hier_out = hier;
        idx_out = idx;
        tr_nat_out = tr_nat;
        return true;
    };
    /* Direct Transform component (e.g. BattleCameraModelUpdater._camera + 0x18). */
    if (check_tr(comp_nat))
        return true;
    /* Unity 6000.3.18f1 (UnityPlayer!Component::get_transform_Injected): 2-hop lookup [comp+0x20]+0x08. */
    static const std::uintptr_t h1_offs[6] = { 0x20, 0x28, 0x30, 0x38, 0x18, 0x10 };
    static const std::uintptr_t h2_offs[6] = { 0x08, 0x00, 0x10, 0x18, 0x20, 0x28 };
    for (int i = 0; i < 6; i++) {
        std::uintptr_t p1 = rdu(comp_nat + h1_offs[i]);
        if (!valid_ptr(p1)) continue;
        for (int j = 0; j < 6; j++) {
            if (check_tr(rdu(p1 + h2_offs[j])))
                return true;
        }
    }
    /* Probe Unity native Component->GameObject->m_Component->Transform across Unity 2022/6000 layouts. */
    static const std::uintptr_t go_offs[6]  = { 0x30, 0x38, 0x28, 0x40, 0x48, 0x20 };
    static const std::uintptr_t vec_offs[8] = { 0x08, 0x10, 0x20, 0x28, 0x30, 0x38, 0x18, 0x40 };
    static const std::uintptr_t slot_offs[5] = { 0x8, 0x10, 0x0, 0x18, 0x20 };
    for (int gi = 0; gi < 6; gi++) {
        std::uintptr_t go_nat = rdu(comp_nat + go_offs[gi]);
        if (!valid_ptr(go_nat)) continue;
        for (int vi = 0; vi < 8; vi++) {
            std::uintptr_t comps = rdu(go_nat + vec_offs[vi]);
            if (!valid_ptr(comps)) continue;
            for (int si = 0; si < 5; si++) {
                if (check_tr(rdu(comps + slot_offs[si])))
                    return true;
            }
        }
    }
    return false;
}

bool comp_to_tr_idx(std::uintptr_t comp_managed, std::uintptr_t& hier_out, int& idx_out, std::uintptr_t& tr_nat_out)
{
    std::uintptr_t comp_nat = valid_ptr(comp_managed) ? rdu(comp_managed + off::cached_ptr) : 0;
    return comp_nat_to_tr_idx(comp_nat, hier_out, idx_out, tr_nat_out);
}

std::uintptr_t find_updater_cam_transform(std::uintptr_t root, int depth)
{
    if (!valid_ptr(root) || depth > 10)
        return 0;
    std::uintptr_t k = 0;
    char cname[64]{};
    if (!read_class_name(root, k, cname, sizeof cname))
        return 0;
    if (std::strcmp(cname, "BattleCameraModelUpdater") == 0)
        return rdu(root + 0x18); /* Transform _camera */
    if (std::strcmp(cname, "List`1") == 0) {
        std::uintptr_t items = rdu(root + off::list_items);
        int cnt = rdi(root + off::list_size);
        if (valid_ptr(items) && cnt > 0 && cnt <= 256) {
            for (int i = 0; i < cnt; i++) {
                std::uintptr_t hit = find_updater_cam_transform(rdu(items + off::arr_data + (std::uintptr_t)i * 8), depth + 1);
                if (hit) return hit;
            }
        }
        return 0;
    }
    std::uintptr_t sub = rdu(root + 0x10);
    if (valid_ptr(sub) && (std::strcmp(cname, "CompositeUpdater") == 0 || std::strcmp(cname, "BattleUpdater") == 0 ||
                           std::strcmp(cname, "BattleScreenUpdater") == 0 || std::strcmp(cname, "BattleCameraUpdater") == 0)) {
        std::uintptr_t hit = find_updater_cam_transform(sub, depth + 1);
        if (hit) return hit;
    }
    if (std::strcmp(cname, "BattleScreensUpdater") == 0) {
        std::uintptr_t hit = find_updater_cam_transform(rdu(root + 0x28), depth + 1);
        if (hit) return hit;
    }
    return 0;
}

std::uintptr_t find_battle_updater()
{
    std::uintptr_t ue = (std::uintptr_t)game_unity_entry_addr();
    if (!valid_ptr(ue))
        return 0;
    std::uintptr_t game = rdu(ue + 0x28);
    if (!valid_ptr(game))
        return 0;
    static const std::uintptr_t sgp_offs[3] = { 0x88, 0x90, 0x98 };
    for (int i = 0; i < 3; i++) {
        std::uintptr_t sgp = rdu(game + sgp_offs[i]);
        std::uintptr_t k = 0;
        char nm[64]{};
        if (valid_ptr(sgp) && read_class_name(sgp, k, nm, sizeof nm) && std::strcmp(nm, "StartGameProcessor") == 0) {
            std::uintptr_t sm = rdu(sgp + 0x20);
            std::uintptr_t cur = valid_ptr(sm) ? rdu(sm + 0x50) : 0;
            if (valid_ptr(cur) && read_class_name(cur, k, nm, sizeof nm) &&
                (std::strcmp(nm, "BattleUpdater") == 0 || std::strcmp(nm, "BattleScreenUpdater") == 0)) {
                return cur;
            }
        }
    }
    return 0;
}

std::uintptr_t resolve_fallback_cam_transform()
{
    std::uintptr_t bu = find_battle_updater();
    if (valid_ptr(bu)) {
        std::uintptr_t hit = find_updater_cam_transform(rdu(bu + 0x128), 0);
        if (hit) return hit;
    }
    std::uintptr_t upd = g_updater.load();
    if (!valid_ptr(upd))
        return 0;
    std::uintptr_t dicts[2] = { rdu(upd + 0x38), rdu(upd + 0x30) };
    for (int d = 0; d < 2; d++) {
        if (!valid_ptr(dicts[d])) continue;
        std::uintptr_t entries = rdu(dicts[d] + 0x18);
        int cnt = rdi(dicts[d] + 0x20);
        if (!valid_ptr(entries) || cnt <= 0 || cnt > 256) continue;
        for (int i = 0; i < cnt; i++) {
            std::uintptr_t val = rdu(entries + off::arr_data + (std::uintptr_t)i * off::entry_size + off::entry_value);
            if (!valid_ptr(val)) continue;
            std::uintptr_t hit = find_updater_cam_transform(val, 0);
            if (hit) return hit;
        }
    }
    return 0;
}

/* Convert world pos/rot into parent-local TransformAccess coordinates (Focus sub_1800FB050). */
bool world_to_local(std::uintptr_t list, std::uintptr_t parents, int idx,
                    const float wpos[3], Quat wrot, float out_lpos[3], Quat& out_lrot)
{
    int chain[16]{};
    int depth = 0;
    int p = rdi(parents + (std::uintptr_t)idx * 4);
    while (p >= 0 && depth < 16) {
        chain[depth++] = p;
        p = rdi(parents + (std::uintptr_t)p * 4);
    }
    float px = wpos[0], py = wpos[1], pz = wpos[2];
    Quat acc_rot{ 0.f, 0.f, 0.f, 1.f };
    for (int i = depth - 1; i >= 0; i--) {
        TrsEntry pe{};
        if (!driver_read(list + (std::uintptr_t)chain[i] * off::trs_size, &pe, sizeof pe))
            return false;
        acc_rot = q_norm(q_mul(acc_rot, pe.rot));
        float d[3] = { px - pe.pos[0], py - pe.pos[1], pz - pe.pos[2] };
        float r[3]{};
        q_rotate(q_conj(pe.rot), d, r);
        float sx = pe.scale[0] == 0.f ? 1.f : pe.scale[0];
        float sy = pe.scale[1] == 0.f ? 1.f : pe.scale[1];
        float sz = pe.scale[2] == 0.f ? 1.f : pe.scale[2];
        px = r[0] / sx;
        py = r[1] / sy;
        pz = r[2] / sz;
    }
    out_lpos[0] = px; out_lpos[1] = py; out_lpos[2] = pz;
    out_lrot = q_norm(q_mul(q_conj(acc_rot), wrot));
    return true;
}

bool local_to_world_rot(std::uintptr_t list, std::uintptr_t parents, int idx, Quat lrot, Quat& out_wrot)
{
    int chain[16]{};
    int depth = 0;
    int p = rdi(parents + (std::uintptr_t)idx * 4);
    while (p >= 0 && depth < 16) {
        chain[depth++] = p;
        p = rdi(parents + (std::uintptr_t)p * 4);
    }
    Quat acc{ 0.f, 0.f, 0.f, 1.f };
    for (int i = depth - 1; i >= 0; i--) {
        TrsEntry pe{};
        if (!driver_read(list + (std::uintptr_t)chain[i] * off::trs_size, &pe, sizeof pe))
            return false;
        acc = q_norm(q_mul(acc, pe.rot));
    }
    out_wrot = q_norm(q_mul(acc, lrot));
    return true;
}

/* ---- Gated Low-Level Input Hook (isolates WASD + Mouse look during FreeCam) ---- */
std::atomic<int>           g_fc_ll_block{ 0 };
std::atomic<int>           g_fc_mdx{ 0 };
std::atomic<int>           g_fc_mdy{ 0 };
std::atomic<int>           g_fc_keymask{ 0 };
std::atomic<long>          g_fc_cx{ 0 };
std::atomic<long>          g_fc_cy{ 0 };
std::atomic<DWORD>         g_fc_hook_tid{ 0 };
std::atomic<HANDLE>        g_fc_hook_th{ nullptr };

static bool fc_game_focused()
{
    if (!g_fc_ll_block.load(std::memory_order_acquire) || menu_on)
        return false;
    HWND gh = (HWND)(std::uintptr_t)g_game_hwnd.load(std::memory_order_relaxed);
    return gh && IsWindow(gh) && GetForegroundWindow() == gh;
}

static void fc_center_cursor()
{
    HWND gh = (HWND)(std::uintptr_t)g_game_hwnd.load(std::memory_order_relaxed);
    RECT rc{};
    if (gh && IsWindow(gh) && GetClientRect(gh, &rc)) {
        POINT pt{ (rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2 };
        ClientToScreen(gh, &pt);
        SetCursorPos(pt.x, pt.y);
    }
    POINT pt{};
    if (GetCursorPos(&pt)) {
        g_fc_cx.store(pt.x, std::memory_order_relaxed);
        g_fc_cy.store(pt.y, std::memory_order_relaxed);
    }
}

static LRESULT CALLBACK fc_ll_kb_proc(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && fc_game_focused()) {
        const KBDLLHOOKSTRUCT* kb = (const KBDLLHOOKSTRUCT*)lp;
        if (kb && !(kb->flags & LLKHF_INJECTED)) {
            int vk = (int)kb->vkCode;
            if (vk != g_fc_key.load(std::memory_order_relaxed)) {
                int bit = 0;
                if (vk == 'W' || vk == VK_UP)    bit = 1;
                else if (vk == 'S' || vk == VK_DOWN) bit = 2;
                else if (vk == 'A' || vk == VK_LEFT) bit = 4;
                else if (vk == 'D' || vk == VK_RIGHT) bit = 8;
                else if (vk == VK_SPACE || vk == VK_PRIOR) bit = 16;
                else if (vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_NEXT) bit = 32;
                else if (vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_SHIFT) bit = 64;
                if (bit) {
                    bool down = (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN);
                    if (down)
                        g_fc_keymask.fetch_or(bit, std::memory_order_relaxed);
                    else if (wp == WM_KEYUP || wp == WM_SYSKEYUP)
                        g_fc_keymask.fetch_and(~bit, std::memory_order_relaxed);
                    return 1; /* block game movement while steering FreeCam */
                }
            }
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

static LRESULT CALLBACK fc_ll_mouse_proc(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && wp == WM_MOUSEMOVE && fc_game_focused()) {
        const MSLLHOOKSTRUCT* ms = (const MSLLHOOKSTRUCT*)lp;
        if (ms && !(ms->flags & LLMHF_INJECTED)) {
            long cx = g_fc_cx.load(std::memory_order_relaxed);
            long cy = g_fc_cy.load(std::memory_order_relaxed);
            long dx = ms->pt.x - cx;
            long dy = ms->pt.y - cy;
            if ((dx != 0 || dy != 0) && dx > -500 && dx < 500 && dy > -500 && dy < 500) {
                g_fc_mdx.fetch_add((int)dx, std::memory_order_relaxed);
                g_fc_mdy.fetch_add((int)dy, std::memory_order_relaxed);
            }
            return 1; /* keep OS cursor anchored; game camera/body stays still */
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

static DWORD WINAPI fc_ll_hook_thread(void*)
{
    MSG msg{};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
    g_fc_hook_tid.store(GetCurrentThreadId(), std::memory_order_release);
    HHOOK kh = SetWindowsHookExW(WH_KEYBOARD_LL, fc_ll_kb_proc, GetModuleHandleW(nullptr), 0);
    HHOOK mh = SetWindowsHookExW(WH_MOUSE_LL, fc_ll_mouse_proc, GetModuleHandleW(nullptr), 0);
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_QUIT) break;
    }
    if (kh) UnhookWindowsHookEx(kh);
    if (mh) UnhookWindowsHookEx(mh);
    g_fc_hook_tid.store(0, std::memory_order_release);
    return 0;
}

static void fc_hooks_start()
{
    if (g_fc_hook_th.load())
        return;
    g_fc_mdx.store(0);
    g_fc_mdy.store(0);
    g_fc_keymask.store(0);
    HANDLE th = CreateThread(nullptr, 0, fc_ll_hook_thread, nullptr, 0, nullptr);
    if (th)
        g_fc_hook_th.store(th, std::memory_order_release);
}

static void fc_hooks_stop()
{
    g_fc_ll_block.store(0, std::memory_order_release);
    g_fc_keymask.store(0);
    g_fc_mdx.store(0);
    g_fc_mdy.store(0);
    DWORD tid = g_fc_hook_tid.load(std::memory_order_acquire);
    if (tid)
        PostThreadMessageW(tid, WM_QUIT, 0, 0);
    HANDLE th = g_fc_hook_th.exchange(nullptr, std::memory_order_acq_rel);
    if (th) {
        WaitForSingleObject(th, 250);
        CloseHandle(th);
    }
}

/* ---- FreeCam Controller ---- */
struct FreeCam {
    bool           active = false;
    bool           brain_en_saved = false;
    bool           use_upd_fallback = false;
    bool           was_menu_on = false;
    std::uintptr_t brain = 0;
    std::uintptr_t brain_klass = 0;
    std::uintptr_t brain_nat = 0;
    unsigned char  orig_brain_en[2]{ 1, 1 };
    struct BrainBackup {
        std::uintptr_t nat;
        unsigned char  orig[2];
    };
    BrainBackup    extra_brains[16]{};
    int            extra_n = 0;
    int            orig_method = 1;
    std::uintptr_t out_cam = 0;
    std::uintptr_t tr_nat = 0;
    std::uintptr_t hier = 0;
    std::uintptr_t list = 0;
    std::uintptr_t parents = 0;
    int            cam_idx = -1;
    TrsEntry       cam_orig{};

    float          yaw = 0.f;
    float          pitch = 0.f;
    float          wpos[3]{};
    unsigned long long last_ms = 0;

    void set_brain_enabled(bool en)
    {
        if (!valid_ptr(brain_nat))
            return;
        unsigned char bytes[2] = { en ? orig_brain_en[0] : (unsigned char)0,
                                   en ? orig_brain_en[1] : (unsigned char)0 };
        if (en && bytes[0] == 0) { bytes[0] = 1; bytes[1] = 1; }
        driver_write(brain_nat + 0x28, bytes, 2);
    }

    void stop()
    {
        fc_hooks_stop();
        if (!active)
            return;
        if (valid_ptr(brain) && rdu(brain) == brain_klass) {
            if (brain_en_saved)
                set_brain_enabled(true);
            if (use_upd_fallback)
                driver_write(brain + OFF_BRAIN_UPDMETHOD, &orig_method, 4);
        }
        for (int i = 0; i < extra_n; i++) {
            if (valid_ptr(extra_brains[i].nat)) {
                unsigned char b[2] = { extra_brains[i].orig[0] ? extra_brains[i].orig[0] : (unsigned char)1,
                                     extra_brains[i].orig[1] ? extra_brains[i].orig[1] : (unsigned char)1 };
                driver_write(extra_brains[i].nat + 0x28, b, 2);
            }
        }
        extra_n = 0;
        if (valid_ptr(list) && cam_idx >= 0 && valid_ptr(hier) && valid_ptr(tr_nat)) {
            std::uintptr_t ptrs = rdu(hier + off::hier_ptrs);
            if (valid_ptr(ptrs) && rdu(ptrs + (std::uintptr_t)cam_idx * 8) == tr_nat)
                driver_write(list + (std::uintptr_t)cam_idx * off::trs_size, &cam_orig, 32);
        }
        active = false;
        brain_en_saved = false;
        use_upd_fallback = false;
        last_ms = 0;
        g_fc_active.store(0);
    }

    bool start(std::uintptr_t br)
    {
        stop();
        if (!valid_ptr(br)) {
            boot_crumb_c("[fc] start fail: invalid brain");
            return false;
        }
        std::uintptr_t bk = rdu(br);
        if (!valid_ptr(bk)) {
            boot_crumb_c("[fc] start fail: invalid brain klass");
            return false;
        }

        /* Primary: CinemachineBrain.m_OutputCamera (+0x50); fallback: BattleCameraModelUpdater / live Camera + cam_fov. */
        std::uintptr_t h = 0, tn = 0;
        int idx = -1;
        std::uintptr_t orig_oc = rdu(br + off::brain_cam);
        std::uintptr_t oc = orig_oc;
        bool tr_ok = valid_ptr(oc) && comp_to_tr_idx(oc, h, idx, tn);
        if (!tr_ok) {
            oc = resolve_fallback_cam_transform();
            tr_ok = valid_ptr(oc) && comp_to_tr_idx(oc, h, idx, tn);
        }
        std::uintptr_t cam_fov_a = g_cam_fov_obj.load();
        std::uintptr_t cam_nat = (valid_ptr(cam_fov_a) && off::cam_fov && cam_fov_a > off::cam_fov) ? (cam_fov_a - off::cam_fov) : 0;
        if (!tr_ok && valid_ptr(cam_nat)) {
            tr_ok = comp_nat_to_tr_idx(cam_nat, h, idx, tn);
            if (tr_ok) oc = cam_nat;
        }
        if (!tr_ok) {
            char msg[160];
            std::uintptr_t onat = valid_ptr(orig_oc) ? rdu(orig_oc + off::cached_ptr) : 0;
            std::snprintf(msg, sizeof msg, "[fc] start fail: br=%llX oc=%llX onat=%llX cam_nat=%llX tr=%llX idx=%d",
                          (unsigned long long)br, (unsigned long long)orig_oc, (unsigned long long)onat,
                          (unsigned long long)cam_nat, (unsigned long long)tn, idx);
            boot_crumb_c(msg);
            return false;
        }
        std::uintptr_t lst = rdu(h + off::hier_list);
        std::uintptr_t par = rdu(h + off::hier_list + 8);
        if (!valid_ptr(lst) || !valid_ptr(par)) {
            boot_crumb_c("[fc] start fail: hier list/parents null");
            return false;
        }
        if (!driver_read(lst + (std::uintptr_t)idx * off::trs_size, &cam_orig, sizeof cam_orig)) {
            boot_crumb_c("[fc] start fail: trs read");
            return false;
        }

        esp_cam_sample cs{};
        bool have_cs = esp_cam_get(cs);

        std::uintptr_t bnat = rdu(br + off::cached_ptr);
        brain_en_saved = false;
        use_upd_fallback = false;
        if (valid_ptr(bnat) && driver_read(bnat + 0x28, orig_brain_en, 2)) {
            brain_nat = bnat;
            brain_en_saved = true;
            set_brain_enabled(false);
        } else {
            bool mok = false;
            orig_method = rdi(br + OFF_BRAIN_UPDMETHOD, &mok);
            if (!mok) return false;
            int manual = 3;
            if (!driver_write(br + OFF_BRAIN_UPDMETHOD, &manual, 4))
                return false;
            use_upd_fallback = true;
        }

        brain = br;
        brain_klass = bk;
        extra_n = 0;
        std::uintptr_t brains[16]{};
        int nb = all_active_brains(brains);
        for (int i = 0; i < nb && extra_n < 16; i++) {
            if (brains[i] == br) continue;
            std::uintptr_t nat = rdu(brains[i] + off::cached_ptr);
            unsigned char ob[2]{};
            if (valid_ptr(nat) && driver_read(nat + 0x28, ob, 2)) {
                extra_brains[extra_n++] = { nat, { ob[0], ob[1] } };
                unsigned char z[2] = { 0, 0 };
                driver_write(nat + 0x28, z, 2);
            }
        }
        out_cam = oc;
        tr_nat = tn;
        hier = h;
        list = lst;
        parents = par;
        cam_idx = idx;
        if (have_cs) {
            wpos[0] = cs.cam[0];
            wpos[1] = cs.cam[1];
            wpos[2] = cs.cam[2];
            float hyp = std::sqrt(cs.fwd[0] * cs.fwd[0] + cs.fwd[2] * cs.fwd[2]);
            yaw = std::atan2(cs.fwd[0], cs.fwd[2]);
            pitch = -std::atan2(cs.fwd[1], hyp > 1e-4f ? hyp : 1e-4f);
        } else {
            wpos[0] = cam_orig.pos[0];
            wpos[1] = cam_orig.pos[1];
            wpos[2] = cam_orig.pos[2];
            yaw = 0.f;
            pitch = 0.f;
        }

        was_menu_on = menu_on;
        if (!menu_on)
            fc_center_cursor();
        fc_hooks_start();
        g_fc_ll_block.store(menu_on ? 0 : 1, std::memory_order_release);

        last_ms = GetTickCount64();
        active = true;
        g_fc_active.store(1);
        return true;
    }

    void tick()
    {
        if (!active)
            return;
        if (rdu(brain) != brain_klass) {
            stop();
            return;
        }
        if (rdu(tr_nat + off::tr_hier) != hier || rdi(tr_nat + off::tr_hier + 8) != cam_idx) {
            stop();
            return;
        }

        /* Keep Brain disabled (ForceBrainOff) so game blends cannot fight FreeCam. */
        if (brain_en_saved) {
            unsigned char cur_en[2]{};
            if (driver_read(brain_nat + 0x28, cur_en, 2) && (cur_en[0] != 0 || cur_en[1] != 0))
                set_brain_enabled(false);
        }

        /* Synchronize LL-hook focus/menu state cleanly without leaving keys stuck. */
        bool focus_now = !menu_on && g_game_hwnd.load() &&
                         GetForegroundWindow() == (HWND)(std::uintptr_t)g_game_hwnd.load();
        if (menu_on && !was_menu_on) {
            g_fc_ll_block.store(0, std::memory_order_release);
            g_fc_keymask.store(0);
            g_fc_mdx.store(0);
            g_fc_mdy.store(0);
        } else if (!menu_on && was_menu_on && focus_now) {
            fc_center_cursor();
            g_fc_mdx.store(0);
            g_fc_mdy.store(0);
            g_fc_ll_block.store(1, std::memory_order_release);
        } else {
            g_fc_ll_block.store(focus_now ? 1 : 0, std::memory_order_release);
        }
        was_menu_on = menu_on;

        unsigned long long now = GetTickCount64();
        float dt = last_ms ? (float)(now - last_ms) * 0.001f : 0.016f;
        last_ms = now;
        if (dt < 0.f) dt = 0.f;
        if (dt > 0.05f) dt = 0.05f;

        if (focus_now) {
            int dx = g_fc_mdx.exchange(0, std::memory_order_relaxed);
            int dy = g_fc_mdy.exchange(0, std::memory_order_relaxed);
            yaw   += (float)dx * 0.0022f;
            pitch += (float)dy * 0.0022f;
        } else {
            g_fc_mdx.store(0);
            g_fc_mdy.store(0);
        }
        if (pitch > 1.48f) pitch = 1.48f;
        if (pitch < -1.48f) pitch = -1.48f;

        Quat wrot = q_from_yaw_pitch(yaw, pitch);
        float fwd[3]{}, right[3]{};
        q_basis(wrot, fwd, right);

        int km = g_fc_keymask.load(std::memory_order_relaxed);
        float mx = 0.f, my = 0.f, mz = 0.f;
        bool fast = false;
        if (focus_now) {
            if ((km & 1)  || (GetAsyncKeyState('W') & 0x8000)) mx += 1.f;
            if ((km & 2)  || (GetAsyncKeyState('S') & 0x8000)) mx -= 1.f;
            if ((km & 8)  || (GetAsyncKeyState('D') & 0x8000)) my += 1.f;
            if ((km & 4)  || (GetAsyncKeyState('A') & 0x8000)) my -= 1.f;
            if ((km & 16) || (GetAsyncKeyState(VK_SPACE) & 0x8000) || (GetAsyncKeyState(VK_PRIOR) & 0x8000)) mz += 1.f;
            if ((km & 32) || (GetAsyncKeyState(VK_LCONTROL) & 0x8000) || (GetAsyncKeyState(VK_NEXT) & 0x8000)) mz -= 1.f;
            fast = (km & 64) || ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
        }
        float mag = std::sqrt(mx * mx + my * my + mz * mz);
        if (mag > 0.001f) {
            float sp = g_fc_speed.load();
            if (sp < 1.f) sp = 1.f;
            if (sp > 60.f) sp = 60.f;
            if (fast) sp *= 3.f;
            float step = (sp * dt) / mag;
            wpos[0] += (fwd[0] * mx + right[0] * my) * step;
            wpos[1] += (fwd[1] * mx + right[1] * my + mz) * step;
            wpos[2] += (fwd[2] * mx + right[2] * my) * step;
        }

        float lpos[3]{};
        Quat lrot_calc{};
        if (world_to_local(list, parents, cam_idx, wpos, wrot, lpos, lrot_calc)) {
            float pkt[7] = { lpos[0], lpos[1], lpos[2], lrot_calc.x, lrot_calc.y, lrot_calc.z, lrot_calc.w };
            driver_write(list + (std::uintptr_t)cam_idx * off::trs_size, pkt, sizeof pkt);
        }
    }
};

/* ---- Open Fullscreen Map Reader (BattleModel + 0x1D8 / 0x1E8) ---- */
void poll_map_state(cam_map_state& ms)
{
    ms = {};
    if (!g_map_esp_on.load())
        return;
    std::uintptr_t bm = g_battle.load();
    if (!valid_ptr(bm))
        return;

    struct { std::uintptr_t dlg; std::uintptr_t markers; std::uintptr_t cfg; } bm_map{};
    if (!driver_read(bm + OFF_BM_MAP_DLG, &bm_map, sizeof bm_map))
        return;
    if (!valid_ptr(bm_map.dlg) || !valid_ptr(bm_map.cfg))
        return;
    if (rdu(bm_map.cfg + OFF_CFG_DLG) != bm_map.dlg)
        return;

    int screen_state = rdi(bm_map.dlg + OFF_DLG_STATE);
    if (screen_state != 1) /* ScreenState.Opened == 1 */
        return;

    std::uintptr_t fs = rdu(bm_map.cfg + OFF_CFG_FULLSCREEN);
    if (!valid_ptr(fs))
        return;

    float v[4]{};
    if (!driver_read(fs + OFF_VAR_POS, v, sizeof v))
        return;
    for (float f : v)
        if (!std::isfinite(f))
            return;
    if (v[3] < 20.f || v[3] > 4000.f || std::fabs(v[0]) > 20000.f || std::fabs(v[1]) > 20000.f)
        return;

    ms.active = 1;
    ms.cx = v[0];
    ms.cz = v[1];
    ms.rot_deg = v[2];
    ms.cam_size = v[3];
}

} // namespace

bool cam_mod_map_get(cam_map_state& out)
{
    for (int tries = 0; tries < 8; tries++) {
        uint32_t s0 = g_map_pub.seq.load(std::memory_order_acquire);
        if (s0 & 1u) {
            YieldProcessor();
            continue;
        }
        cam_map_state tmp = g_map_pub.st;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (g_map_pub.seq.load(std::memory_order_acquire) == s0) {
            out = tmp;
            return true;
        }
    }
    return false;
}

void cam_mod_start()
{
    static std::atomic<int> once{ 0 };
    if (once.exchange(1))
        return;

    HANDLE th = CreateThread(nullptr, 0, [](void*) -> DWORD {
        FovState fov_st{};
        FreeCam  fc{};
        KeyState fov_ks{};
        KeyState fc_ks{};
        unsigned long long last_map_ms = 0;

        while (g_esp_run.load()) {
            std::uintptr_t brains[16]{};
            int nb = all_active_brains(brains);
            std::uintptr_t brain = (nb > 0) ? brains[0] : 0;

            /* --- FOV Changer --- */
            int fov_mode = g_fov_mode.load();
            if (fov_mode < 0 || fov_mode > 2) fov_mode = 0;
            bool want_fov = fov_ks.evaluate(g_fov_on.load(), g_fov_key.load(), fov_mode, fov_mode == 0);
            g_fov_active.store(want_fov ? 1 : 0);
            static std::uintptr_t s_cam_fov_addr = 0;
            static float          s_base_fov     = 60.f;
            static bool           s_have_base    = false;
            std::uintptr_t cam_fov_a = g_cam_fov_obj.load();
            if (!want_fov && fov_st.n == 0 && valid_ptr(cam_fov_a) && !valid_ptr(s_cam_fov_addr)) {
                float cur = 0.f;
                if (rdf(cam_fov_a, cur) && cur >= 30.f && cur <= 120.f) {
                    s_base_fov = cur;
                    s_have_base = true;
                    fov_st.fallback_orig = cur;
                }
            }
            if (want_fov && nb > 0) {
                int fv = g_fov_val.load();
                if (fv < 40) fv = 40;
                if (fv > 140) fv = 140;
                fov_st.fallback_orig = s_have_base ? s_base_fov : 60.f;
                for (int i = 0; i < nb; i++)
                    fov_st.tick_apply(brains[i], (float)fv);
                fov_st.apply_mixing_updater(g_updater.load(), (float)fv);
                std::uintptr_t bu = find_battle_updater();
                if (valid_ptr(bu))
                    fov_st.apply_battle_screen_view(rdu(bu + 0x10), (float)fv);
                if (valid_ptr(cam_fov_a)) {
                    if (!valid_ptr(s_cam_fov_addr)) {
                        s_cam_fov_addr = cam_fov_a;
                        if (!s_have_base) {
                            float cur = 0.f;
                            if (rdf(cam_fov_a, cur) && cur >= 30.f && cur <= 120.f && std::fabs(cur - (float)fv) > 0.5f) {
                                s_base_fov = cur;
                                s_have_base = true;
                            }
                        }
                    }
                    float ffv = (float)fv;
                    driver_write(cam_fov_a, &ffv, sizeof ffv);
                }
            } else {
                if (fov_st.n > 0)
                    fov_st.restore_all();
                float rest = s_have_base ? s_base_fov : 60.f;
                if (valid_ptr(s_cam_fov_addr)) {
                    driver_write(s_cam_fov_addr, &rest, sizeof rest);
                    s_cam_fov_addr = 0;
                } else if (valid_ptr(cam_fov_a) && s_have_base) {
                    float cur = 0.f;
                    if (rdf(cam_fov_a, cur) && std::fabs(cur - rest) > 1.f)
                        driver_write(cam_fov_a, &rest, sizeof rest);
                }
            }

            /* --- FreeCam (g_fc_mode: 0=Toggle, 1=Hold -> KeyState 1=Toggle, 2=Hold) --- */
            int fc_on_flag = g_fc_on.load();
            int fc_m = g_fc_mode.load();
            int ks_mode = (fc_m == 1) ? 2 : 1;
            bool want_fc = fc_ks.evaluate(fc_on_flag, g_fc_key.load(), ks_mode, ks_mode == 1);

            if (want_fc) {
                if (!fc.active) {
                    for (int i = 0; i < nb && !fc.active; i++)
                        fc.start(brains[i]);
                    if (!fc.active && fc_m == 0)
                        fc_ks.toggled = false;
                }
                if (fc.active)
                    fc.tick();
            } else if (fc.active) {
                fc.stop();
            }

            /* --- Open Fullscreen Map poll (~25 Hz) --- */
            unsigned long long now = GetTickCount64();
            if (now - last_map_ms >= 40) {
                last_map_ms = now;
                cam_map_state ms{};
                poll_map_state(ms);
                map_pub_write(ms);
            }

            Sleep((fc.active || want_fov) ? 1 : 10);
        }

        fc.stop();
        fov_st.restore_all();
        return 0;
    }, nullptr, 0, nullptr);
    if (th)
        CloseHandle(th);
}
