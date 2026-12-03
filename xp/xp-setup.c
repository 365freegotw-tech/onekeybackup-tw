#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY "C:\\grldr=\"OneKeyBackup TW XP32\""
#define BOOTINI "C:\\boot.ini"
#define LOADER "C:\\grldr"
#define SOURCE "D:\\OneKeyBackup\\boot\\grldr"
#define BACKUP "D:\\OneKeyBackup\\boot\\boot.ini.original"
#define MENU "C:\\menu.lst"
#define SOURCE_MENU "D:\\OneKeyBackup\\boot\\menu.lst"

static void fail(const char *message) {
    fprintf(stderr, "FAIL: %s (Win32=%lu)\n", message, GetLastError());
    exit(1);
}

static unsigned long long usage(const char *drive, unsigned long long *total, unsigned long long *free_bytes) {
    ULARGE_INTEGER avail, size, free_all;
    if (!GetDiskFreeSpaceExA(drive, &avail, &size, &free_all)) fail("GetDiskFreeSpaceEx");
    *total = size.QuadPart;
    *free_bytes = avail.QuadPart;
    return size.QuadPart - free_all.QuadPart;
}

static void require_label(const char *drive, const char *expected) {
    char label[MAX_PATH], fs[MAX_PATH];
    if (!GetVolumeInformationA(drive, label, sizeof(label), NULL, NULL, NULL, fs, sizeof(fs))) fail("GetVolumeInformation");
    if (_stricmp(label, expected) || _stricmp(fs, "NTFS")) {
        fprintf(stderr, "FAIL: %s must be NTFS labeled %s (got %s / %s)\n", drive, expected, label, fs);
        exit(1);
    }
}

static char *read_file(const char *path, DWORD *length) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    char *data;
    DWORD size, got;
    if (h == INVALID_HANDLE_VALUE) fail(path);
    size = GetFileSize(h, NULL);
    if (size == INVALID_FILE_SIZE || size > 65536) fail("boot.ini size");
    data = (char *)malloc(size + 1);
    if (!data) fail("malloc");
    if (!ReadFile(h, data, size, &got, NULL) || got != size) fail("ReadFile");
    CloseHandle(h);
    data[size] = 0;
    *length = size;
    return data;
}

static void write_file(const char *path, const char *data, DWORD length) {
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD wrote;
    if (h == INVALID_HANDLE_VALUE) fail(path);
    if (!WriteFile(h, data, length, &wrote, NULL) || wrote != length || !FlushFileBuffers(h)) fail("WriteFile");
    CloseHandle(h);
}

int main(void) {
    unsigned long long c_total, c_free, d_total, d_free, estimate, required;
    DWORD len, attrs;
    char *original, *section, *next, *new_content;
    char tmp[] = "C:\\boot.ini.okbtmp";
    char answer[16];

    require_label("C:\\", "OKB_SYSTEM");
    require_label("D:\\", "OKB_DATA");
    estimate = usage("C:\\", &c_total, &c_free);
    usage("D:\\", &d_total, &d_free);
    required = (estimate / 10) * 11 + ((estimate % 10) * 11 + 9) / 10;
    printf("C used estimate: %llu bytes; D free: %llu; D total: %llu; minimum: %llu\n", estimate, d_free, d_total, required);
    if (d_total < required || d_free < required) {
        fprintf(stderr, "FAIL: D does not have 1.1x estimated backup size. C and boot.ini untouched.\n");
        return 1;
    }
    if (GetFileAttributesA("C:\\ntldr") == INVALID_FILE_ATTRIBUTES) fail("NTLDR not on C");
    if (GetFileAttributesA(SOURCE) == INVALID_FILE_ATTRIBUTES) fail("D boot loader missing");
    if (GetFileAttributesA(SOURCE_MENU) == INVALID_FILE_ATTRIBUTES) fail("D menu missing");
    original = read_file(BOOTINI, &len);
    if (strstr(original, ENTRY)) {
        if (GetFileAttributesA(LOADER) == INVALID_FILE_ATTRIBUTES) fail("boot.ini entry exists but loader is missing");
        puts("Boot entry already present.");
        free(original);
        return 0;
    }
    section = strstr(original, "[operating systems]");
    if (!section || memchr(original, 0, len) || strstr(original, "C:\\grldr=")) {
        fprintf(stderr, "FAIL: boot.ini missing operating systems section, contains NUL, or conflicts with grldr.\n");
        return 1;
    }
    next = strchr(section, '\n');
    if (!next) { fprintf(stderr, "FAIL: malformed boot.ini\n"); return 1; }
    next++;
    if (strchr(next, '[')) { fprintf(stderr, "FAIL: unexpected later boot.ini section\n"); return 1; }
    if (GetFileAttributesA(LOADER) != INVALID_FILE_ATTRIBUTES) {
        fprintf(stderr, "FAIL: C:\\grldr already exists; preserving it.\n");
        return 1;
    }
    if (GetFileAttributesA(MENU) != INVALID_FILE_ATTRIBUTES) {
        fprintf(stderr, "FAIL: C:\\menu.lst already exists; preserving it.\n");
        return 1;
    }
    if (GetFileAttributesA(tmp) != INVALID_FILE_ATTRIBUTES) {
        fprintf(stderr, "FAIL: old temporary boot.ini exists; preserving it.\n");
        return 1;
    }
    if (!CopyFileA(BOOTINI, BACKUP, TRUE) && GetLastError() != ERROR_FILE_EXISTS) fail("boot.ini backup");
    if (!CopyFileA(SOURCE, LOADER, TRUE)) fail("copy boot loader");
    if (!CopyFileA(SOURCE_MENU, MENU, TRUE)) fail("copy boot menu");
    new_content = (char *)malloc(len + sizeof(ENTRY) + 4);
    if (!new_content) fail("malloc");
    memcpy(new_content, original, len);
    if (len && original[len - 1] != '\n') { new_content[len++] = '\r'; new_content[len++] = '\n'; }
    memcpy(new_content + len, ENTRY "\r\n", sizeof(ENTRY "\r\n") - 1);
    len += sizeof(ENTRY "\r\n") - 1;
    attrs = GetFileAttributesA(BOOTINI);
    if (attrs == INVALID_FILE_ATTRIBUTES) fail("boot.ini attributes");
    if (!SetFileAttributesA(BOOTINI, attrs & ~FILE_ATTRIBUTE_READONLY)) fail("clear boot.ini readonly");
    write_file(tmp, new_content, len);
    if (!MoveFileExA(tmp, BOOTINI, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) fail("replace boot.ini");
    if (!SetFileAttributesA(BOOTINI, attrs)) fail("restore boot.ini attributes");
    puts("PASS: boot.ini entry added; original backed up on D. Reboot now? [y/N]");
    if (fgets(answer, sizeof(answer), stdin) && (answer[0] == 'y' || answer[0] == 'Y')) {
        HANDLE token;
        TOKEN_PRIVILEGES tp;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) fail("OpenProcessToken");
        if (!LookupPrivilegeValueA(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid)) fail("LookupPrivilegeValue");
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (!AdjustTokenPrivileges(token, FALSE, &tp, 0, NULL, NULL) || GetLastError() != ERROR_SUCCESS) fail("AdjustTokenPrivileges");
        CloseHandle(token);
        if (!ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_APPLICATION)) fail("ExitWindowsEx");
    }
    free(original);
    free(new_content);
    return 0;
}
