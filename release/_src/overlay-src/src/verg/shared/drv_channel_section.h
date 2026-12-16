#pragma once

/* sng: Phase 2 rename. `.rdata2` reads as ordinary MSVC read-only data noise
   instead of a purpose-built channel name. Must match driver_egor/shared/. */
#define DRV_CHANNEL_SECTION_NAME ".rdata2"
