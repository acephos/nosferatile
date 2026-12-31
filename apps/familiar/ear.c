// Windows says what happens to other programs' windows by calling this in the thread that asked. It passes on what
// is about a window itself, not a part of one, as a message to that same thread.
__declspec(dllimport) int PostThreadMessageW(unsigned, unsigned, unsigned long long, unsigned long long);
__declspec(dllimport) unsigned GetCurrentThreadId(void);
static void nf_ear(void *hook, unsigned event, unsigned long long h, int object, int child, unsigned thread, unsigned when) {
    if (h && !object && !child) PostThreadMessageW(GetCurrentThreadId(), 0x8036, event, h);
}
unsigned long long nf_ear_at(void) { return (unsigned long long)nf_ear; }
