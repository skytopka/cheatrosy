#pragma once
#include "driver-read-scatter/driver_read_scatter.h"
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

constexpr int esp_tries_max = 12;

struct esp_th {
    std::uintptr_t hier;
    int idx;
    int pad;
};

struct esp_set {
    std::uintptr_t hier;
    std::uintptr_t list;
    std::uintptr_t cnat;
    unsigned mask;
    int cidx;
    int cn;
    int bn[20];
    int node[256];
    int par[256];
    int at[256];
};

struct esp_cent {
    int id;
    int tries;
    float tall;
    int role;
    std::uintptr_t model;
    std::uintptr_t view;
    std::uintptr_t prim;
    char name[40];
    char item[40];
    esp_set hs; // bit 0 root, bits 1..19 hips spine chest neck head shoulders arms legs
    std::uintptr_t set_move;
    float hist[5][19][3];
    unsigned hmask[5];
    int hi;
    float lsk[19][3];
    unsigned lmask;
    float lpos[3];
    int skip;
    int lazy;
    int stale;
};

struct esp_scan_st {
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> sec; // gc heap sections, sorted and merged
    std::size_t idx;
    std::uintptr_t next;
    std::uintptr_t base;
    std::size_t size;
    std::size_t done;
};

struct dhdr {
    std::uintptr_t entries;
    int count;
    int rest[3];
};

struct esp_state {
    std::uintptr_t ga, gasz;
    std::uintptr_t klass, upk;
    std::uintptr_t battle, updater;
    std::uintptr_t cam, ents, dict, views, sdict;
    int self, raw, ok, n, miss, bad;
    std::uintptr_t self_model;
    unsigned char d_hdr[24];
    unsigned char v_hdr[24];
    unsigned char n_hdr[24];
    esp_cent e[48];
    std::vector<drv_span> sp;
    std::vector<unsigned char> buf;
    esp_scan_st sc;
    std::vector<std::pair<std::uintptr_t, std::uintptr_t>> ups;
    std::vector<std::uint64_t> sbuf;
    std::uint64_t upd_t;
    std::uint64_t miss_t;
    std::uint64_t resolve_due;
    std::uint64_t resolve_retry;
};

int esp_resolver(esp_state& s, unsigned long pid);
