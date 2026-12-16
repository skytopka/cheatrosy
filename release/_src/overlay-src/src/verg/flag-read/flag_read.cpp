#include "flag_read.h"
#include "offsets-load/offsets_load.h"
#include "driver-read-scatter/driver_read_scatter.h"
#include <Windows.h>
#include <cstring>

void flag_read(const std::uintptr_t* model, int n, unsigned* out)
{
    if (n > 48)
        n = 48;
    if (n < 0)
        n = 0;
    for (int i = 0; i < n; i++)
        out[i] = 0;
    const std::uintptr_t hop[8] = {
        off::bc_sprint, off::bc_reload, off::bc_crouch, off::bc_armor,
        off::bc_vehicle, off::bc_arrest, off::bc_melee, off::bc_knock
    };
    const std::uintptr_t inner[8] = {
        off::pm_data, off::wr_state, off::cr_down, off::pm_data,
        off::inv_ent, off::arr_state, off::mel_hit, off::ko_phase
    };
    std::uintptr_t child[48][8]{};
    drv_span sp[384];
    int m = 0;
    auto add = [&](std::uintptr_t a, std::uint32_t sz, std::uint32_t at) {
        if (a <= 0xffff || m >= 384)
            return;
        sp[m].address = a;
        sp[m].size = sz;
        sp[m].offset = at;
        m++;
    };
    for (int i = 0; i < n; i++) {
        if (model[i] <= 0xffff)
            continue;
        for (int k = 0; k < 8; k++)
            add(model[i] + hop[k], 8, (std::uint32_t)((i * 8 + k) * 8));
    }
    if (!m || !driver_read_scatter(sp, (std::size_t)m, child, sizeof child, true))
        return;
    unsigned char raw[48 * 72]{};
    m = 0;
    for (int i = 0; i < n; i++) {
        int base = i * 72;
        for (int k = 0; k < 8; k++)
            add(child[i][k] + inner[k], 8, (std::uint32_t)(base + k * 8));
        add(child[i][7] + off::ko_surrender, 3, (std::uint32_t)(base + 64));
    }
    if (!m || !driver_read_scatter(sp, (std::size_t)m, raw, sizeof raw, true))
        return;
    unsigned char val[48][8][8]{};
    m = 0;
    for (int i = 0; i < n; i++) {
        std::uintptr_t data[8]{};
        std::memcpy(data, raw + i * 72, sizeof data);
        add(data[0] + off::prim_value, 1, (std::uint32_t)(i * 64 + 0));
        add(data[1] + off::prim_value, 8, (std::uint32_t)(i * 64 + 8));
        add(data[2] + off::prim_value, 1, (std::uint32_t)(i * 64 + 16));
        add(data[3] + off::prim_value, 1, (std::uint32_t)(i * 64 + 24));
        add(data[4] + off::prim_value, 4, (std::uint32_t)(i * 64 + 32));
        add(data[5] + off::prim_value, 8, (std::uint32_t)(i * 64 + 40));
        add(data[6] + off::prim_value, 8, (std::uint32_t)(i * 64 + 48));
        add(data[7] + off::prim_value, 8, (std::uint32_t)(i * 64 + 56));
    }
    if (m && !driver_read_scatter(sp, (std::size_t)m, val, sizeof val, true))
        return;
    std::uintptr_t seat_prim[48]{};
    std::uintptr_t seat_obj[48]{};
    m = 0;
    for (int i = 0; i < n; i++)
        add(child[i][4] + off::inv_ent + 8, 8, (std::uint32_t)(i * 8));
    if (m)
        driver_read_scatter(sp, (std::size_t)m, seat_prim, sizeof seat_prim, true);
    m = 0;
    for (int i = 0; i < n; i++)
        add(seat_prim[i] + off::prim_value, 8, (std::uint32_t)(i * 8));
    if (m && !driver_read_scatter(sp, (std::size_t)m, seat_obj, sizeof seat_obj, true))
        std::memset(seat_obj, 0, sizeof seat_obj);
    std::uintptr_t kind[48][3]{};
    std::uintptr_t strp[48][3]{};
    for (int i = 0; i < n; i++) {
        std::memcpy(&kind[i][0], val[i][1], 8);
        std::memcpy(&kind[i][1], val[i][7], 8);
        std::memcpy(&kind[i][2], val[i][5], 8);
    }
    m = 0;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 3; k++)
            add(kind[i][k] + off::ident_id, 8, (std::uint32_t)((i * 3 + k) * 8));
    if (m)
        driver_read_scatter(sp, (std::size_t)m, strp, sizeof strp, true);
    int slen[48][3]{};
    m = 0;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 3; k++)
            add(strp[i][k] + off::str_len, 4, (std::uint32_t)((i * 3 + k) * 4));
    if (m)
        driver_read_scatter(sp, (std::size_t)m, slen, sizeof slen, true);
    wchar_t sch[48][3][24]{};
    m = 0;
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) {
            int ln = slen[i][k];
            if (ln < 1 || ln > 24 || strp[i][k] <= 0xffff)
                continue;
            add(strp[i][k] + off::str_chars, (std::uint32_t)(ln * 2), (std::uint32_t)((i * 3 + k) * 48));
        }
    }
    if (m)
        driver_read_scatter(sp, (std::size_t)m, sch, sizeof sch, true);
    std::uintptr_t end_at = off::ko_end ? off::ko_end : 0x10;
    std::uintptr_t end_prim[48]{};
    m = 0;
    for (int i = 0; i < n; i++)
        add(child[i][7] + end_at, 8, (std::uint32_t)(i * 8));
    if (m)
        driver_read_scatter(sp, (std::size_t)m, end_prim, sizeof end_prim, true);
    const long long ko_none = (long long)((unsigned long long)1 << 63);
    long long end_ts[48];
    for (int i = 0; i < n; i++)
        end_ts[i] = ko_none;
    m = 0;
    for (int i = 0; i < n; i++)
        add(end_prim[i] + off::prim_value, 8, (std::uint32_t)(i * 8));
    if (m)
        driver_read_scatter(sp, (std::size_t)m, end_ts, sizeof end_ts, true);
    auto same = [](const wchar_t* w, int ln, const char* s) {
        if (ln < 1 || ln > 24)
            return false;
        int i = 0;
        for (; s[i]; i++) {
            if (i >= ln || w[i] != (wchar_t)s[i])
                return false;
        }
        return i == ln;
    };
    struct mel { std::uintptr_t model; long long hit; unsigned long long till; };
    static mel seen[48]{};
    unsigned long long now = GetTickCount64();
    for (int i = 0; i < n; i++) {
        unsigned f = 0;
        const unsigned char* mark = raw + i * 72 + 64;
        long long hit = 0;
        std::memcpy(&hit, val[i][6], 8);
        if (same(sch[i][1], slen[i][1], "knocked_out") && end_ts[i] > 0
            && !same(sch[i][2], slen[i][2], "getting_up")
            && val[i][0][0] != 1 && seat_obj[i] <= 0xffff)
            f |= fl_knocked;
        if (same(sch[i][0], slen[i][0], "precast") || same(sch[i][0], slen[i][0], "cast"))
            f |= fl_reload;
        if (same(sch[i][2], slen[i][2], "handcuff") || same(sch[i][2], slen[i][2], "arresting") || same(sch[i][2], slen[i][2], "arresting_from_knockout") || same(sch[i][2], slen[i][2], "getting_up") || same(sch[i][2], slen[i][2], "arrested"))
            f |= fl_arrest;
        if (mark[1] == 1)
            f |= fl_cuffing;
        if (mark[2] == 1)
            f |= fl_cuffed;
        if (mark[0] == 1)
            f |= fl_surrender;
        if (val[i][0][0] == 1)
            f |= fl_sprint;
        if (val[i][2][0] == 1)
            f |= fl_crouch;
        if (seat_obj[i] > 0xffff)
            f |= fl_vehicle;
        if (val[i][3][0] == 1)
            f |= fl_armor;
        int slot = -1;
        for (int s = 0; s < 48; s++) {
            if (seen[s].model == model[i]) {
                slot = s;
                break;
            }
            if (slot < 0 && !seen[s].model)
                slot = s;
        }
        if (slot >= 0) {
            if (seen[slot].model != model[i] || seen[slot].hit != hit) {
                seen[slot].model = model[i];
                seen[slot].hit = hit;
                seen[slot].till = hit ? now + 700 : 0;
            }
            if (hit && now < seen[slot].till)
                f |= fl_melee;
        }
        out[i] = f;
    }
}
