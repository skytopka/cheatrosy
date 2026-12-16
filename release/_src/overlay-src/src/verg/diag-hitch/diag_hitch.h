#pragma once
#include <atomic>

/* sng: minimal diag-hitch for the modules we compile (drv-wait, drv-wait-idle).
   Full diag-hitch module skipped (lives in verg UI path). */

enum {
    dg_vtx, dg_idx, dg_vtx_peak, dg_bg_cap, dg_vb, dg_rects, dg_clip, dg_fuse,
    dg_frame, dg_flush, dg_cam_age, dg_snap_age, dg_world_age,
    dg_cam_gap, dg_rd_gap, dg_scatter, dg_resolve, dg_resp,
    dg_idle, dg_drops, dg_why, dg_scans, dg_world,
    dg_mem, dg_ws, dg_handles, dg_gdi,
    dg_n
};

extern std::atomic<int> g_diag[dg_n];
