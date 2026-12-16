#pragma once

/* Phase 2 op 10: VEIL. hide=1 unlinks the overlay's own EPROCESS from
   ActiveProcessLinks. hide=0 is a successful no-op in the driver (restore is
   intentionally unsupported; see events.h::Veil). */
bool driver_hide_self(int hide);
