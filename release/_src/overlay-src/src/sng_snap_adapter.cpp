/* sng_snap_adapter.cpp — convert verg's esp_frame (filled by his batched
   scatter-reader) into our RR_PLAYER[] + RR_CAMERA shape so esp.cpp,
   aim.cpp/dead, chams, radar, etc. keep working unchanged.

   Replaces ~1 second of synchronous rr_game.c reads with one triple-buffer
   copy. Called from main.cpp reader_thread_body instead of game_snapshot().

   Fields NOT carried by esp_frame (chams palette, vehicle pose, loot flags,
   occupants list): left zero. Our ESP code tolerates that via valid/nbones
   checks. If a feature relies on one of those, plumb it in here. */

#include "overlay.hpp"
#include "verg/esp-cache/esp_cache.h"
#include "verg/esp-snap-get/esp_snap_get.h"

extern "C" {
    #include "rrtool/rr_game.h"
    extern unsigned long g_rr_pid;
}

#include <cmath>
#include <cstring>

/* Verg bone layout (sk[19][3]) maps to our RR_PLAYER.bone[] indices via these
   slots. esp.cpp::best_bones and draw_skeleton reference RR_BONE_HEAD etc. —
   see rr_body_joints.h. Verg's ordering (from aim-bone/aim_bone.cpp):
      0 hips  1 spine0 2 spine1 3 spine2 4 chest 5 neck 6 head
      7 lshoulder 8 lelbow 9 lhand 10 lhand_tip
      11 rshoulder 12 relbow 13 rhand 14 rhand_tip
      15 lknee 16 lfoot 17 rknee 18 rfoot
   Our RR_MAX_BONES/RR_BONE_* layout aligns closely; we use the direct map. */
static const int BONE_MAP[19] = {
    /* 0 */ 3,   /* hips → pelvis (our 3) */
    /* 1 */ 2,   /* spine0 → chest-ish (our 2) */
    /* 2 */ 2,
    /* 3 */ 2,
    /* 4 */ 2,
    /* 5 */ 1,   /* neck */
    /* 6 */ 0,   /* head */
    /* 7 */ 4,   /* lshoulder → L arm start */
    /* 8 */ 5,
    /* 9 */ 6,
    /* 10 */ 6,
    /* 11 */ 7,  /* rshoulder → R arm start */
    /* 12 */ 8,
    /* 13 */ 9,
    /* 14 */ 9,
    /* 15 */ 10, /* lknee */
    /* 16 */ 11, /* lfoot */
    /* 17 */ 12, /* rknee */
    /* 18 */ 13, /* rfoot */
};

extern "C" int sng_snapshot_from_verg(RR_PLAYER* out, int max, RR_CAMERA* cam)
{
    if (!out || max <= 0) return 0;
    esp_frame f;
    if (!esp_snap_get(f)) {
        /* Cache not yet populated — return empty. Reader will try again next tick. */
        if (cam) std::memset(cam, 0, sizeof(*cam));
        return 0;
    }

    /* Camera straight from esp_frame. */
    if (cam) {
        cam->pos.x = f.cam[0];  cam->pos.y = f.cam[1];  cam->pos.z = f.cam[2];
        cam->fwd.x = f.fwd[0];  cam->fwd.y = f.fwd[1];  cam->fwd.z = f.fwd[2];
        cam->right.x = f.right[0]; cam->right.y = f.right[1]; cam->right.z = f.right[2];
        cam->up.x = f.up[0];   cam->up.y = f.up[1];   cam->up.z = f.up[2];
        cam->fov = f.fov;
        cam->rot.x = cam->rot.y = cam->rot.z = 0.f;
        cam->rot.w = 1.f;
        cam->valid = (cam->fov > 1.f && std::isfinite(f.cam[0])) ? 1 : 0;
        cam->model_source = 0;
    }

    int n = f.n;
    if (n > max) n = max;
    if (n > (int)(sizeof(f.e) / sizeof(f.e[0]))) n = (int)(sizeof(f.e) / sizeof(f.e[0]));

    for (int i = 0; i < n; ++i) {
        const esp_ent& e = f.e[i];
        RR_PLAYER& p = out[i];
        std::memset(&p, 0, sizeof(p));

        p.id = e.id;
        p.valid = 1;
        p.pos.x = e.fx;  p.pos.y = e.fy;  p.pos.z = e.fz;   /* feet */
        p.head.x = e.hx; p.head.y = e.hy; p.head.z = e.hz;  /* head */

        /* Distance from camera — verg's frame doesn't carry it, compute. */
        if (cam && cam->valid) {
            float dx = p.pos.x - cam->pos.x;
            float dy = p.pos.y - cam->pos.y;
            float dz = p.pos.z - cam->pos.z;
            p.dist = std::sqrt(dx*dx + dy*dy + dz*dz);
        }

        /* Bones — copy verg's 19 into our bone[] slots. */
        p.nbones = 14;   /* number of distinct slots we fill */
        for (int b = 0; b < 19 && b < RR_MAX_BONES; ++b) {
            int slot = BONE_MAP[b];
            if (slot < 0 || slot >= RR_MAX_BONES) continue;
            p.bone[slot][0] = e.sk[b][0];
            p.bone[slot][1] = e.sk[b][1];
            p.bone[slot][2] = e.sk[b][2];
        }
        p.bone_group[0] = 0;  /* head */
        p.bone_group[1] = 1;  /* neck */
        p.bone_group[2] = 2;  /* chest */
        p.bone_group[3] = 3;  /* pelvis */
        p.mesh_bones = 1;
        p.full_rig = (e.mask != 0) ? 1 : 0;

        /* Name + weapon. */
        std::strncpy(p.name, e.name, sizeof(p.name) - 1);
        std::strncpy(p.weapon, e.item, sizeof(p.weapon) - 1);

        /* Role — verg uses int 0/1/2 (cop/robber/citizen), our code expects a string.
           Map to a short label so faction coloring + friend highlight still work. */
        static const char* k_roles[3] = { "cop", "robber", "citizen" };
        if (e.role >= 0 && e.role < 3)
            std::strncpy(p.role, k_roles[e.role], sizeof(p.role) - 1);

        /* Relationship — treat esp_ent.mate as teammate hint. */
        if (e.mate) p.relationships = 1;   /* RR_REL_TEAMMATE */

        /* Vehicle: esp_frame doesn't carry this per-entity. Left zero —
           our vehicle ESP falls back to its own cache from rr_game. */
        p.inveh = 0;
        p.vehicle_id = -1;

        /* Health/knocked/armor: not in esp_frame. Our ESP box color scheme
           uses faction, not HP, so leaving health=-1 is fine. */
        p.health = -1;
        p.knocked = 0;
        p.armor = -1;
        p.crouch = -1;

        p.local = 0;   /* esp_frame filters out self already */
        p.dead = 0;
    }

    return n;
}
