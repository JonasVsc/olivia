#include "native.h"

#define COBJMACROS
#define CONST_VTABLE
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <versionhelpers.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static bool local_drive(const wchar_t *path) {
    if (!path[0] || path[1] != L':' || path[2] != L'\\') {
        return false;
    }
    wchar_t drive[] = {path[0], L':', L'\\', 0};
    UINT type = GetDriveTypeW(drive);
    return type == DRIVE_FIXED || type == DRIVE_REMOVABLE;
}

desktop_result native_pick(void *owner, const char *title, char *path, char *error) {
    IFileOpenDialog *dialog = NULL;
    IShellItem *item = NULL;
    PWSTR selected = NULL;
    wchar_t label[256];
    FILEOPENDIALOGOPTIONS options = 0;
    HRESULT hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                  &IID_IFileOpenDialog, (void **)&dialog);
    if (SUCCEEDED(hr)) {
        hr = IFileOpenDialog_GetOptions(dialog, &options);
    }
    if (SUCCEEDED(hr)) {
        hr = IFileOpenDialog_SetOptions(dialog, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
                                        FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT |
                                        FOS_NODEREFERENCELINKS);
    }
    if (SUCCEEDED(hr)) {
        hr = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, title, -1, label, 256)
             ? IFileOpenDialog_SetTitle(dialog, label) : E_INVALIDARG;
    }
    if (SUCCEEDED(hr)) {
        hr = IFileOpenDialog_Show(dialog, owner);
    }
    if (SUCCEEDED(hr)) {
        hr = IFileOpenDialog_GetResult(dialog, &item);
    }
    if (SUCCEEDED(hr)) {
        hr = IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &selected);
    }
    desktop_result result = DESKTOP_ERROR;
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        result = DESKTOP_CANCEL;
    } else if (FAILED(hr)) {
        snprintf(error, ERROR_BYTES, "Folder picker unavailable (0x%08lX). Start Windows Explorer and try again.",
                 (unsigned long)hr);
    } else if (!local_drive(selected)) {
        snprintf(error, ERROR_BYTES, "Choose a folder on a local drive.");
    } else {
        char utf8[PATH_BYTES];
        int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, selected, -1,
                                       utf8, PATH_BYTES, NULL, NULL);
        if (bytes > 0) {
            memcpy(path, utf8, (size_t)bytes);
            result = DESKTOP_OK;
        } else {
            snprintf(error, ERROR_BYTES, "Choose a shorter folder path with valid Unicode text.");
        }
    }
    CoTaskMemFree(selected);
    if (item) {
        IShellItem_Release(item);
    }
    if (dialog) {
        IFileOpenDialog_Release(dialog);
    }
    return result;
}

static bool recycle_candidate(const char *path, wchar_t *wide) {
    return IsWindows8OrGreater() &&
           MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, MAX_PATH) &&
           local_drive(wide) && wide[3];
}

static bool recycle_volume(const wchar_t *wide) {
    wchar_t volume[MAX_PATH];
    SHQUERYRBINFO info = {.cbSize = sizeof(info)};
    return GetVolumePathNameW(wide, volume, MAX_PATH) && wcslen(volume) == 3 &&
           GetDriveTypeW(volume) == DRIVE_FIXED && SHQueryRecycleBinW(volume, &info) == S_OK;
}

bool native_can_trash(const char *path) {
    wchar_t wide[MAX_PATH];
    return recycle_candidate(path, wide) && recycle_volume(wide);
}

typedef IFileOperationProgressSink sink;
typedef struct {
    sink base;
    LONG refs;
    wchar_t path[MAX_PATH];
    HANDLE original;
    HRESULT status;
    bool refused;
    bool recycled;
} recycle_guard;

static ULONG STDMETHODCALLTYPE retain(sink *self) {
    return (ULONG)InterlockedIncrement(&((recycle_guard *)self)->refs);
}

static ULONG STDMETHODCALLTYPE release(sink *self) {
    recycle_guard *guard = (recycle_guard *)self;
    LONG refs = InterlockedDecrement(&guard->refs);
    if (!refs) {
        if (guard->original != INVALID_HANDLE_VALUE) {
            CloseHandle(guard->original);
        }
        free(guard);
    }
    return (ULONG)refs;
}

static HRESULT STDMETHODCALLTYPE query(sink *self, REFIID iid, void **object) {
    *object = NULL;
    if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID_IFileOperationProgressSink)) {
        return E_NOINTERFACE;
    }
    retain(self);
    *object = self;
    return S_OK;
}

static HANDLE open_folder(const wchar_t *path) {
    return CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
}

static bool same_folder(recycle_guard *guard, IShellItem *item) {
    PWSTR current = NULL;
    if (!item || FAILED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &current))) {
        return false;
    }
    bool matches = wcscmp(guard->path, current) == 0;
    CoTaskMemFree(current);
    if (!matches) {
        return false;
    }
    HANDLE folder = open_folder(guard->path);
    if (folder == INVALID_HANDLE_VALUE) {
        return false;
    }
    FILE_ID_INFO before, after;
    FILE_ATTRIBUTE_TAG_INFO tag;
    matches = GetFileInformationByHandleEx(folder, FileAttributeTagInfo, &tag, sizeof(tag)) &&
              (tag.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == FILE_ATTRIBUTE_DIRECTORY &&
              GetFileInformationByHandleEx(guard->original, FileIdInfo, &before, sizeof(before)) &&
              GetFileInformationByHandleEx(folder, FileIdInfo, &after, sizeof(after)) &&
              before.VolumeSerialNumber == after.VolumeSerialNumber &&
              memcmp(&before.FileId, &after.FileId, sizeof(before.FileId)) == 0;
    CloseHandle(folder);
    return matches;
}

// The shell can drop the recycle flag (for example, on an oversized item).
// Veto the actual transfer in that case, including any retry as a plain delete.
static HRESULT STDMETHODCALLTYPE pre_delete(sink *self, DWORD flags, IShellItem *item) {
    recycle_guard *guard = (recycle_guard *)self;
    if (!(flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) || !same_folder(guard, item)) {
        guard->refused = true;
        return E_ABORT;
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE post_delete(sink *self, DWORD flags, IShellItem *item,
                                             HRESULT status, IShellItem *bin_item) {
    (void)flags;
    (void)item;
    recycle_guard *guard = (recycle_guard *)self;
    guard->status = status;
    guard->recycled = SUCCEEDED(status) && bin_item != NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE timer(sink *self) {
    (void)self;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE finish(sink *self, HRESULT status) {
    (void)self;
    (void)status;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE progress(sink *self, UINT total, UINT done) {
    (void)self;
    (void)total;
    (void)done;
    return S_OK;
}

// Only a single DeleteItem is queued. Reject any other kind of operation.
static HRESULT STDMETHODCALLTYPE pre_rename(sink *self, DWORD flags, IShellItem *item, LPCWSTR name) {
    (void)self;
    (void)flags;
    (void)item;
    (void)name;
    return E_ABORT;
}

static HRESULT STDMETHODCALLTYPE post_rename(sink *self, DWORD flags, IShellItem *item,
                                             LPCWSTR name, HRESULT status, IShellItem *created) {
    (void)status;
    (void)created;
    return pre_rename(self, flags, item, name);
}

static HRESULT STDMETHODCALLTYPE pre_transfer(sink *self, DWORD flags, IShellItem *item,
                                              IShellItem *target, LPCWSTR name) {
    (void)target;
    return pre_rename(self, flags, item, name);
}

static HRESULT STDMETHODCALLTYPE post_transfer(sink *self, DWORD flags, IShellItem *item, IShellItem *target,
                                               LPCWSTR name, HRESULT status, IShellItem *created) {
    (void)target;
    return post_rename(self, flags, item, name, status, created);
}

static HRESULT STDMETHODCALLTYPE post_new(sink *self, DWORD flags, IShellItem *item, LPCWSTR name,
                                          LPCWSTR source, DWORD attributes, HRESULT status, IShellItem *created) {
    (void)source;
    (void)attributes;
    return post_rename(self, flags, item, name, status, created);
}

static const IFileOperationProgressSinkVtbl callbacks = {
    query, retain, release, timer, finish, pre_rename, post_rename,
    pre_transfer, post_transfer, pre_transfer, post_transfer, pre_delete, post_delete,
    pre_rename, post_new, progress, timer, timer, timer
};

desktop_result native_trash(void *owner, const char *path, char *error) {
    recycle_guard *guard = calloc(1, sizeof(*guard));
    if (!guard || !recycle_candidate(path, guard->path)) {
        free(guard);
        snprintf(error, ERROR_BYTES, "Recycle Bin unavailable for this folder.");
        return DESKTOP_ERROR;
    }
    guard->base.lpVtbl = &callbacks;
    guard->refs = 1;
    guard->original = open_folder(guard->path);
    if (guard->original == INVALID_HANDLE_VALUE || !recycle_volume(guard->path)) {
        release(&guard->base);
        snprintf(error, ERROR_BYTES, "Recycle Bin unavailable for this folder.");
        return DESKTOP_ERROR;
    }
    IShellItem *item = NULL;
    IFileOperation *operation = NULL;
    BOOL aborted = FALSE;
    HRESULT hr = SHCreateItemFromParsingName(guard->path, NULL, &IID_IShellItem, (void **)&item);
    if (SUCCEEDED(hr)) {
        hr = CoCreateInstance(&CLSID_FileOperation, NULL, CLSCTX_INPROC_SERVER,
                              &IID_IFileOperation, (void **)&operation);
    }
    if (SUCCEEDED(hr)) {
        hr = IFileOperation_SetOwnerWindow(operation, owner);
    }
    if (SUCCEEDED(hr)) {
        hr = IFileOperation_SetOperationFlags(operation, FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE |
                                              FOF_NOERRORUI | FOF_SILENT | FOF_NO_CONNECTED_ELEMENTS);
    }
    if (SUCCEEDED(hr)) {
        hr = IFileOperation_DeleteItem(operation, item, &guard->base);
    }
    if (SUCCEEDED(hr)) {
        hr = IFileOperation_PerformOperations(operation);
        HRESULT check = IFileOperation_GetAnyOperationsAborted(operation, &aborted);
        if (SUCCEEDED(hr)) {
            hr = check;
        }
    }
    if (operation) {
        IFileOperation_Release(operation);
    }
    if (item) {
        IShellItem_Release(item);
    }
    desktop_result result = DESKTOP_ERROR;
    if (guard->refused) {
        snprintf(error, ERROR_BYTES, "The folder changed or Windows cannot recycle it. Move canceled.");
    } else if (guard->recycled && SUCCEEDED(hr) && !aborted) {
        result = DESKTOP_OK;
    } else if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED) || guard->status == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        result = DESKTOP_CANCEL;
    } else {
        snprintf(error, ERROR_BYTES, "Windows could not confirm the move to the Recycle Bin (0x%08lX). Check the folder.",
                 (unsigned long)(FAILED(guard->status) ? guard->status : hr));
    }
    release(&guard->base);
    return result;
}
