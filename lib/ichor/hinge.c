// Two things Blood 0.0.28 can't say yet: where an exported function is, and a counter that several threads share.
typedef unsigned long long u64;
long long _InterlockedExchangeAdd64(long long volatile *, long long);
#pragma intrinsic(_InterlockedExchangeAdd64)
unsigned nf_lap(u64);
u64 nf_lap_at(void) { return (u64)nf_lap; }
u64 nf_next(u64 at) { return (u64)_InterlockedExchangeAdd64((long long volatile *)at, 1); }
