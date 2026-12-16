#pragma once
#include <atomic>
#include <cstdint>

struct cfg_aim {
    int on;
    int key;
    int recoil;
    int spread;
    int fov_on;
    int fov_r;
    int fov_style;
    unsigned fov_col;
    int who;
    int bone;
    int bone_mode;
    int pool;
    int rand_bone;
    int rand_us;
    int hit_on;
    int hit_pct;
    int method;
    int smooth;
    int speed;
    int pred_x;
    int pred_y;
    int pred;
    int sticky;
    int skip_ko;
    int closest;
    int dist;
    int tracer;
    unsigned tracer_col;
    int skip_team;
};

struct cfg_esp {
    int box;
    int fill;
    int skel;
    int head;
    int name;
    int cat;
    int item;
    int sources;
    int box_type;
    int item_mode;
    int skip_fac;
    int flags;
    unsigned box_col;
    unsigned fill_col;
    unsigned skel_col;
    unsigned head_col;
    unsigned name_col;
    unsigned item_col;
    unsigned flag_col;
    unsigned flag_mask;
    int fac_on[3];
    unsigned fac_box[3];
    unsigned fac_name[3];
    unsigned fac_el[3];
    int friend_on;
    int friend_mode;
    unsigned friend_col;
    int chams;
    int cham_wall;
    unsigned cham_col;
    unsigned cham_wall_col;
    int dist;
    unsigned dist_col;
};

struct cfg_tb {
    int on;
    int mode;
    int key;
    int who;
    unsigned bones;
    int delay_ms;
    int cd_ms;
    int scale;
    int dist;
    int hit_pct;
    int skip_team;
    int skip_friends;
    int skip_ko;
    int skip_veh;
    int req_ads;
};

struct cfg_hud {
    int menu_key;
    int theme;
    int radar;
    int radar_x;
    int radar_y;
    int kb;
    int kb_x;
    int kb_y;
    int kb_show;
};

extern cfg_aim g_cfg_sa;
extern cfg_aim g_cfg_ab;
extern cfg_tb g_cfg_tb;
extern cfg_esp g_cfg_esp;
extern cfg_hud g_cfg_hud;
extern std::atomic<int> g_cfg_rev;

int cfg_io(int op, const char* name, char* buf, int cap);
