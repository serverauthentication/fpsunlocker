#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wininet.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static char* fetch_url(const char* url) {
    HINTERNET hi = InternetOpenA("fpscap/1.0", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!hi) return NULL;
    HINTERNET hu = InternetOpenUrlA(hi, url, NULL, 0,
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE | INTERNET_FLAG_NO_CACHE_WRITE, 0);
    if (!hu) { InternetCloseHandle(hi); return NULL; }
    size_t cap = 131072, total = 0;
    char* buf = (char*)malloc(cap);
    DWORD rd = 0;
    while (InternetReadFile(hu, buf + total, (DWORD)(cap - total - 1), &rd) && rd > 0) {
        total += rd;
        if (total + 4096 >= cap) { cap *= 2; buf = (char*)realloc(buf, cap); }
    }
    buf[total] = '\0';
    InternetCloseHandle(hu); InternetCloseHandle(hi);
    return buf;
}

static int json_read(const char* json, const char* section, const char* field, uint64_t* out) {
    char needle[128];
    snprintf(needle, sizeof(needle), "\"%s\"", section);
    const char* sec = strstr(json, needle);
    if (!sec) return 0;
    const char* bo = strchr(sec + strlen(needle), '{');
    if (!bo) return 0;
    const char* bc = strchr(bo, '}');
    if (!bc) return 0;
    snprintf(needle, sizeof(needle), "\"%s\"", field);
    const char* fld = strstr(bo, needle);
    if (!fld || fld >= bc) return 0;
    const char* col = strchr(fld + strlen(needle), ':');
    if (!col || col >= bc) return 0;
    col++;
    while (*col == ' ' || *col == '\t' || *col == '\r' || *col == '\n') col++;
    char* end;
    *out = (uint64_t)strtoull(col, &end, 10);
    return end != col;
}

static DWORD find_pid(void) {
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 pe; pe.dwSize = sizeof(pe);
    if (Process32First(snap, &pe))
        do { if (_stricmp(pe.szExeFile, "RobloxPlayerBeta.exe") == 0) { pid = pe.th32ProcessID; break; } }
        while (Process32Next(snap, &pe));
    CloseHandle(snap);
    return pid;
}

static uintptr_t get_base(HANDLE proc) {
    uintptr_t base = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetProcessId(proc));
    MODULEENTRY32 me; me.dwSize = sizeof(me);
    if (Module32First(snap, &me))
        do { if (_stricmp(me.szModule, "RobloxPlayerBeta.exe") == 0) { base = (uintptr_t)me.modBaseAddr; break; } }
        while (Module32Next(snap, &me));
    CloseHandle(snap);
    return base;
}

static int rmem(HANDLE p, uintptr_t a, void* b, size_t s) { SIZE_T r=0; return ReadProcessMemory(p,(LPCVOID)a,b,s,&r)&&r==s; }
static int wmem(HANDLE p, uintptr_t a, const void* b, size_t s) { SIZE_T r=0; return WriteProcessMemory(p,(LPVOID)a,b,s,&r)&&r==s; }

int main(void) {
    SetConsoleOutputCP(65001);
    printf("Fetching offsets...\n");
    char* json = fetch_url("https://imtheo.lol/Offsets/Offsets.json");
    if (!json) { printf("Failed to fetch offsets.\n"); getchar(); return 1; }
    uint64_t ts_ptr_off = 0, ts_fps_off = 0;
    if (!json_read(json, "TaskScheduler", "Pointer", &ts_ptr_off) ||
        !json_read(json, "TaskScheduler", "MaxFPS", &ts_fps_off)) {
        printf("Failed to parse offsets.\n"); free(json); getchar(); return 1;
    }
    free(json);

    printf("Waiting for Roblox");
    DWORD pid = 0;
    while (!pid) { pid = find_pid(); if (!pid) { printf("."); fflush(stdout); Sleep(1000); } }
    printf("\n");

    HANDLE proc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!proc) { printf("OpenProcess failed (%lu). Run as Administrator.\n", GetLastError()); getchar(); return 1; }

    uintptr_t base = get_base(proc);
    uintptr_t ts = 0;
    if (!rmem(proc, base + (uintptr_t)ts_ptr_off, &ts, sizeof(ts)) || !ts) {
        printf("Failed to read TaskScheduler.\n"); CloseHandle(proc); getchar(); return 1;
    }

    uintptr_t fps_addr = ts + (uintptr_t)ts_fps_off;
    printf("Ready. Type 0 to exit.\n\n");

    for (;;) {
        int target = 0;
        printf("FPS: ");
        fflush(stdout);
        scanf("%d", &target);
        int c; while ((c = getchar()) != '\n' && c != EOF) {}
        if (target == 0) break;
        if (target < 1 || target > 10000) { printf("Enter 1-10000.\n"); continue; }
        double delay = 1.0 / (double)target;
        if (wmem(proc, fps_addr, &delay, sizeof(delay)))
            printf("Set to %d FPS.\n", target);
        else
            printf("Write failed (%lu).\n", GetLastError());
    }

    CloseHandle(proc);
    return 0;
}
