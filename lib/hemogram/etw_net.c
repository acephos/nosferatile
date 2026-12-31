#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <stddef.h>
#include <stdint.h>

/* Bytes sent and received by each process, as the kernel's own trace of TCP and UDP tells them. The newer provider,
   Microsoft-Windows-Kernel-Network, is no use: Windows 11 26200 loses every one of its events, whoever listens.
   One book is written while the other is read, so nobody waits, and a process that has ended leaves no trace behind. */
#define SLOTS 1024

typedef struct { uint32_t pid; uint32_t none; uint64_t bytes; } Slot;
static Slot g_books[2][SLOTS];
static volatile LONG g_open;

static TRACEHANDLE g_trace = INVALID_PROCESSTRACE_HANDLE;
static HANDLE g_thread;

static const WCHAR SESS_NAME[] = L"NosferatilePulseNet";

/* The first part of the numbers that TCP's and UDP's events go by. */
#define TCP_EVENTS 0x9a280ac0u
#define UDP_EVENTS 0xbf3a50c5u
/* Sent and received, over IPv4 and then IPv6. The others tell the same bytes again ("copied"), or none. */
#define WANTED (1u << 10 | 1u << 11 | 1u << 26 | 1u << 27)

static uint32_t place(uint32_t pid) { return (pid * 2654435761u) >> 22; }

void hg_etw_note(uint32_t kind, uint32_t pid, uint32_t bytes) {
    if (kind > 31 || !(WANTED >> kind & 1) || !pid) return;
    Slot *book = g_books[g_open & 1];
    uint32_t s = place(pid);
    for (uint32_t step = 0; step < 64; step++, s = (s + 1) & (SLOTS - 1)) {
        if (!book[s].pid) book[s].pid = pid;
        if (book[s].pid == pid) { book[s].bytes += bytes; return; }
    }
}

static VOID WINAPI net_cb(PEVENT_RECORD ev) {
    /* Each of them begins with the process and the size. */
    uint32_t whose = ev->EventHeader.ProviderId.Data1;
    if ((whose != TCP_EVENTS && whose != UDP_EVENTS) || ev->UserDataLength < 8) return;
    const uint32_t *u = (const uint32_t *)ev->UserData;
    hg_etw_note(ev->EventHeader.EventDescriptor.Opcode, u[0], u[1]);
}

uint64_t hg_etw_pid(uint32_t pid) {
    const Slot *book = g_books[(g_open & 1) ^ 1];
    uint32_t s = place(pid);
    for (uint32_t step = 0; step < 64 && book[s].pid; step++, s = (s + 1) & (SLOTS - 1)) {
        if (book[s].pid == pid) return book[s].bytes;
    }
    return 0;
}

static DWORD WINAPI net_thread(LPVOID unused) {
    (void)unused;
    ProcessTrace(&g_trace, 1, NULL, NULL);
    return 0;
}

typedef struct { EVENT_TRACE_PROPERTIES p; WCHAR name[64]; } Props;

static void tell_session(ULONG what) {
    Props props;
    ZeroMemory(&props, sizeof(props));
    props.p.Wnode.BufferSize = sizeof(props);
    props.p.LoggerNameOffset = offsetof(Props, name);
    ControlTraceW(0, SESS_NAME, &props.p, what);
}

/* Closes the book that was written, so that hg_etw_pid can read it, and opens the other one empty.
   Windows hands events over when it likes, up to a second late: asked for them each time, a steady stream looks steady. */
void hg_etw_turn(void) {
    LONG next = (g_open & 1) ^ 1;
    ZeroMemory(g_books[next], sizeof(g_books[next]));
    InterlockedExchange(&g_open, next);
    if (g_thread) tell_session(EVENT_TRACE_CONTROL_FLUSH);
}

/* 0 when it runs, or else Windows' error. Needs administrator rights. */
uint32_t hg_etw_start(void) {
    if (g_thread) return 0;
    /* One that was left behind by a crash. */
    tell_session(EVENT_TRACE_CONTROL_STOP);
    Props props;
    ZeroMemory(&props, sizeof(props));
    props.p.Wnode.BufferSize = sizeof(props);
    props.p.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    props.p.Wnode.ClientContext = 1;
    props.p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_SYSTEM_LOGGER_MODE;
    props.p.EnableFlags = EVENT_TRACE_FLAG_NETWORK_TCPIP;
    props.p.BufferSize = 64;
    props.p.FlushTimer = 1;
    props.p.LoggerNameOffset = offsetof(Props, name);
    TRACEHANDLE sess;
    ULONG rc = StartTraceW(&sess, SESS_NAME, &props.p);
    if (rc != ERROR_SUCCESS) return rc;

    EVENT_TRACE_LOGFILEW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.LoggerName = (LPWSTR)SESS_NAME;
    lf.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    lf.EventRecordCallback = net_cb;
    g_trace = OpenTraceW(&lf);
    if (g_trace == INVALID_PROCESSTRACE_HANDLE) rc = GetLastError();
    else {
        g_thread = CreateThread(NULL, 0, net_thread, NULL, 0, NULL);
        if (g_thread) return 0;
        rc = GetLastError();
        CloseTrace(g_trace);
        g_trace = INVALID_PROCESSTRACE_HANDLE;
    }
    tell_session(EVENT_TRACE_CONTROL_STOP);
    return rc ? rc : 1;
}

void hg_etw_stop(void) {
    if (!g_thread) return;
    CloseTrace(g_trace);
    g_trace = INVALID_PROCESSTRACE_HANDLE;
    tell_session(EVENT_TRACE_CONTROL_STOP);
    WaitForSingleObject(g_thread, 2000);
    CloseHandle(g_thread);
    g_thread = NULL;
    ZeroMemory(g_books, sizeof(g_books));
}
