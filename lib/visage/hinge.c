// Blood 0.0.28 can export a function to C but can't say where it is, and Windows wants to be told.
// Every program with a window has an `nf_proc` for its messages and an `nf_errand` for its second thread.
// These stand in for them where there is no program: in the tests.
__attribute__((weak)) unsigned long long nf_proc(unsigned long long h, unsigned m, unsigned long long w, unsigned long long l) { return 0; }
__attribute__((weak)) unsigned nf_errand(unsigned long long at) { return 0; }
unsigned long long nf_proc_at(void) { return (unsigned long long)nf_proc; }
unsigned long long nf_errand_at(void) { return (unsigned long long)nf_errand; }

// Dark or light pop-up menus, which Windows only offers without a name: 135 says which, 136 makes it so. Builds
// before 18362 have something else there. The build number is at the same place in every process.
__declspec(dllimport) void *LoadLibraryExW(const unsigned short *, void *, unsigned);
__declspec(dllimport) void *GetProcAddress(void *, const char *);
void nf_gloom(unsigned how) {
    static const unsigned short name[] = {'u', 'x', 't', 'h', 'e', 'm', 'e', '.', 'd', 'l', 'l', 0};
    if (*(volatile unsigned *)0x7FFE0260 < 18362) return;
    void *lib = LoadLibraryExW(name, 0, 0x800);
    if (!lib) return;
    void (*choose)(unsigned) = (void (*)(unsigned))GetProcAddress(lib, (const char *)135);
    void (*flush)(void) = (void (*)(void))GetProcAddress(lib, (const char *)136);
    if (choose) choose(how);
    if (flush) flush();
}
