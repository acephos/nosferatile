// Blood 0.0.28 can export a function to C but can't say where it is, and Windows wants to be told. These say it, and
// stand in for the functions where there is no program: in the tests.
#define CROSSING(kind, name, ...) \
    __attribute__((weak)) kind name(__VA_ARGS__) { return 0; } \
    unsigned long long name##_at(void) { return (unsigned long long)name; }
typedef unsigned long long u64;
CROSSING(u64, nf_proc, u64 h, unsigned m, u64 w, u64 l)
CROSSING(int, nf_each, u64 h, u64 at)
CROSSING(int, nf_ear, u64 hook, unsigned event, u64 h, int object, int child, unsigned thread, unsigned when)
CROSSING(int, nf_ask, u64 me, u64 kind, u64 out)
CROSSING(unsigned, nf_hold, u64 me)
CROSSING(int, nf_heed, u64 me, unsigned event, u64 a, unsigned b)
