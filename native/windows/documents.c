// <documents> on Windows: the system's open and save dialogs (comdlg32, loaded at run time).
// Types and extensions come from the registry. Answers go to the "documents" channel
// (src/documents.esk).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <commdlg.h>
#include "ui_native.h"

typedef BOOL(WINAPI *DialogFn)(OPENFILENAMEW *);
typedef DWORD(WINAPI *ErrorFn)(void);

static HMODULE dialogs(void) {
    static HMODULE lib;
    if (!lib) lib = LoadLibraryW(L"comdlg32.dll");
    return lib;
}

static void answer(int request, const char *word, const char *files) {
    size_t size = strlen(word) + strlen(files) + 16;
    char *text = (char *)malloc(size);
    if (!text) return;
    snprintf(text, size, "%d %s%s", request, word, files);
    ui_native_emit("documents", text);
    free(text);
}

// The person closed the dialog, unless it says it failed.
static void closed(int request) {
    ErrorFn error = dialogs() ? (ErrorFn)(void *)GetProcAddress(dialogs(), "CommDlgExtendedError") : NULL;
    answer(request, error && error() == 0 ? "cancelled" : "failed", "");
}

// The MIME type of an extension with its dot, or "".
static void mimeOf(const wchar_t *extension, char *out, int size) {
    wchar_t type[128];
    DWORD bytes = sizeof type;
    out[0] = 0;
    if (RegGetValueW(HKEY_CLASSES_ROOT, extension, L"Content Type", RRF_RT_REG_SZ, NULL, type, &bytes) == ERROR_SUCCESS)
        WideCharToMultiByte(CP_UTF8, 0, type, -1, out, size, NULL, NULL);
}

// The record of `path` at the end of `files`.
static void record(char **files, const wchar_t *path) {
    const wchar_t *name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    const wchar_t *dot = wcsrchr(name, L'.');
    char type[128] = "";
    if (dot) mimeOf(dot, type, sizeof type);
    WIN32_FILE_ATTRIBUTE_DATA info;
    long long size = -1;
    if (GetFileAttributesExW(path, GetFileExInfoStandard, &info)) size = ((long long)info.nFileSizeHigh << 32) | info.nFileSizeLow;
    int path_bytes = WideCharToMultiByte(CP_UTF8, 0, path, -1, NULL, 0, NULL, NULL);
    int name_bytes = WideCharToMultiByte(CP_UTF8, 0, name, -1, NULL, 0, NULL, NULL);
    size_t used = strlen(*files), room = used + (size_t)path_bytes + (size_t)name_bytes + sizeof type + 40;
    char *grown = (char *)realloc(*files, room);
    if (!grown) return;
    *files = grown;
    char *at = grown + used;
    *at++ = '\x1e';
    WideCharToMultiByte(CP_UTF8, 0, path, -1, at, path_bytes, NULL, NULL);
    at += path_bytes - 1;
    *at++ = '\x1f';
    WideCharToMultiByte(CP_UTF8, 0, name, -1, at, name_bytes, NULL, NULL);
    at += name_bytes - 1;
    snprintf(at, room - (size_t)(at - grown), "\x1f%s\x1f%lld", type, size);
}

static void pattern(wchar_t *out, size_t size, const wchar_t *extension) {
    size_t used = wcslen(out);
    if (used + wcslen(extension) + 4 < size) swprintf(out + used, size - used, L"%ls*%ls", used ? L";" : L"", extension);
}

// "pdf,image/*" as "*.pdf;*.png;...": a MIME type is every extension registered with it.
static void patterns(const char *types, wchar_t *out, size_t size) {
    out[0] = 0;
    char *list = _strdup(types);
    for (char *item = list ? strtok(list, ",") : NULL; item; item = strtok(NULL, ",")) {
        if (!strchr(item, '/')) {
            wchar_t extension[64] = L".";
            if (MultiByteToWideChar(CP_UTF8, 0, item, -1, extension + 1, 63)) pattern(out, size, extension);
            continue;
        }
        if (!strcmp(item, "*/*")) { out[0] = 0; break; }
        size_t length = strlen(item);
        int whole = item[length - 1] != '*';
        wchar_t key[256];
        for (DWORD i = 0;; i++) {
            DWORD chars = 256;
            LONG status = RegEnumKeyExW(HKEY_CLASSES_ROOT, i, key, &chars, NULL, NULL, NULL, NULL);
            // The extensions come first in order; past them there is nothing to look at.
            if (status != ERROR_SUCCESS || key[0] > L'.') break;
            if (key[0] != L'.') continue;
            char type[128];
            mimeOf(key, type, sizeof type);
            if (whole ? !_stricmp(type, item) : !_strnicmp(type, item, length - 1)) pattern(out, size, key);
        }
    }
    free(list);
}

void documents_native_open(int request, const char *types, int multiple) {
    DialogFn open = dialogs() ? (DialogFn)(void *)GetProcAddress(dialogs(), "GetOpenFileNameW") : NULL;
    enum { kRoom = 65536, kFilter = 8192 };
    wchar_t *file = (wchar_t *)calloc(kRoom, sizeof(wchar_t));
    wchar_t *filter = (wchar_t *)calloc(kFilter * 2 + 4, sizeof(wchar_t));
    if (!open || !file || !filter) { free(file); free(filter); answer(request, "failed", ""); return; }
    patterns(types, filter, kFilter);
    // The filter's name is the patterns themselves, then the patterns.
    size_t length = wcslen(filter);
    if (length) memcpy(filter + length + 1, filter, length * sizeof(wchar_t));
    OPENFILENAMEW dialog;
    memset(&dialog, 0, sizeof dialog);
    dialog.lStructSize = sizeof dialog;
    dialog.hwndOwner = ui_native_window();
    dialog.lpstrFilter = length ? filter : L"*.*\0*.*\0";
    dialog.lpstrFile = file;
    dialog.nMaxFile = kRoom;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_HIDEREADONLY | (multiple ? OFN_ALLOWMULTISELECT : 0);
    if (!open(&dialog)) { free(file); free(filter); closed(request); return; }
    char *files = (char *)calloc(1, 1);
    // Several: the folder, then each name, ended by an empty one. One: its whole path.
    const wchar_t *name = file + wcslen(file) + 1;
    if (!multiple || !*name) record(&files, file);
    else {
        for (; *name; name += wcslen(name) + 1) {
            size_t size = wcslen(file) + wcslen(name) + 2;
            wchar_t *path = (wchar_t *)malloc(size * sizeof(wchar_t));
            if (!path) break;
            swprintf(path, size, L"%ls%ls%ls", file, file[wcslen(file) - 1] == L'\\' ? L"" : L"\\", name);
            record(&files, path);
            free(path);
        }
    }
    answer(request, "ready", files);
    free(files);
    free(file);
    free(filter);
}

void documents_native_save(int request, const char *name, const char *type, const unsigned char *data, int length) {
    (void)type;
    DialogFn save = dialogs() ? (DialogFn)(void *)GetProcAddress(dialogs(), "GetSaveFileNameW") : NULL;
    if (!save) { answer(request, "failed", ""); return; }
    // The dialog runs the window's messages, and the app's bytes may go while it does.
    unsigned char *kept = (unsigned char *)malloc(length ? (size_t)length : 1);
    if (!kept) { answer(request, "failed", ""); return; }
    memcpy(kept, data, (size_t)length);
    wchar_t file[MAX_PATH * 4] = L"";
    MultiByteToWideChar(CP_UTF8, 0, name, -1, file, sizeof file / sizeof file[0]);
    const wchar_t *dot = wcsrchr(file, L'.');
    wchar_t extension[64] = L"", filter[256] = L"";
    if (dot && wcslen(dot) < 60) {
        wcscpy(extension, dot + 1);
        swprintf(filter, 120, L"*%ls", dot);
        size_t size = wcslen(filter);
        memcpy(filter + size + 1, filter, size * sizeof(wchar_t));
        memcpy(filter + 2 * size + 2, L"*.*\0*.*\0", 9 * sizeof(wchar_t));
    }
    OPENFILENAMEW dialog;
    memset(&dialog, 0, sizeof dialog);
    dialog.lStructSize = sizeof dialog;
    dialog.hwndOwner = ui_native_window();
    dialog.lpstrFilter = filter[0] ? filter : L"*.*\0*.*\0";
    dialog.lpstrFile = file;
    dialog.nMaxFile = sizeof file / sizeof file[0];
    dialog.lpstrDefExt = extension[0] ? extension : NULL;
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_HIDEREADONLY;
    if (!save(&dialog)) { free(kept); closed(request); return; }
    FILE *out = _wfopen(file, L"wb");
    int ok = out && fwrite(kept, 1, (size_t)length, out) == (size_t)length;
    if (out && fclose(out) != 0) ok = 0;
    free(kept);
    if (!ok) { answer(request, "failed", ""); return; }
    char *files = (char *)calloc(1, 1);
    record(&files, file);
    answer(request, "saved", files);
    free(files);
}
