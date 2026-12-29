#define _GNU_SOURCE
#include "process.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

bool process_start(process *job, const char *const *args) {
    // All arguments are paths or configured CMake options. None may contain
    // a literal quote. Double trailing backslashes before the closing quote.
    wchar_t command[32767];
    int used = 0;
    for (size_t i = 0; args[i]; ++i) {
        if (used >= 32763 || strchr(args[i], '"')) {
            return false;
        }
        command[used++] = L'"';
        int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, args[i], -1,
                                    command + used, 32764 - used);
        if (!n) {
            return false;
        }
        used += n - 1;
        int pos = used;
        while (command[pos - 1] == L'\\') {
            if (used >= 32764) {
                return false;
            }
            command[used++] = L'\\';
            --pos;
        }
        command[used++] = L'"';
        command[used++] = L' ';
    }
    command[used] = 0;

    HANDLE read, write;
    SECURITY_ATTRIBUTES attributes = {sizeof attributes, NULL, TRUE};
    if (!CreatePipe(&read, &write, &attributes, 65536)) {
        return false;
    }
    STARTUPINFOW startup = {.cb = sizeof startup, .dwFlags = STARTF_USESTDHANDLES,
                            .hStdOutput = write, .hStdError = write};
    PROCESS_INFORMATION info = {0};
    const bool ok = SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0) &&
        CreateProcessW(NULL, command, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                       NULL, NULL, &startup, &info);
    CloseHandle(write);
    if (!ok) {
        CloseHandle(read);
        return false;
    }
    CloseHandle(info.hThread);
    *job = (process){(intptr_t)info.hProcess, (intptr_t)read};
    return true;
}

process_result process_poll(process *job, char *output) {
    HANDLE child = (HANDLE)job->child, pipe = (HANDLE)job->output;
    DWORD ready = 0, count = 0, code = 1;
    bool done = WaitForSingleObject(child, 0) == WAIT_OBJECT_0;
    if (PeekNamedPipe(pipe, NULL, 0, NULL, &ready, NULL) && ready) {
        ReadFile(pipe, output, min(ready, OUTPUT_BYTES - 1), &count, NULL);
    }
    output[count] = 0;
    if (!done || count) {
        return RUNNING;
    }
    GetExitCodeProcess(child, &code);
    CloseHandle(pipe);
    CloseHandle(child);
    return code == 0 ? SUCCEEDED_EXIT : FAILED_EXIT;
}
#else
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

bool process_start(process *job, const char *const *args) {
    int pipe_fd[2];
    if (pipe2(pipe_fd, O_CLOEXEC)) {
        return false;
    }
    posix_spawn_file_actions_t actions;
    pid_t pid;
    bool ok = false;
    if (posix_spawn_file_actions_init(&actions) == 0) {
        ok = fcntl(pipe_fd[0], F_SETFL, O_NONBLOCK) == 0 &&
             !posix_spawn_file_actions_adddup2(&actions, pipe_fd[1], STDOUT_FILENO) &&
             !posix_spawn_file_actions_adddup2(&actions, pipe_fd[1], STDERR_FILENO) &&
             !posix_spawn(&pid, args[0], &actions, NULL, (char *const *)args, environ);
        posix_spawn_file_actions_destroy(&actions);
    }
    close(pipe_fd[1]);
    if (!ok) {
        close(pipe_fd[0]);
        return false;
    }
    *job = (process){pid, pipe_fd[0]};
    return true;
}

process_result process_poll(process *job, char *output) {
    int status = 0;
    if (job->child > 0) {
        pid_t result = waitpid((pid_t)job->child, &status, WNOHANG);
        if (result > 0) {
            job->child = WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
        } else if (result < 0 && errno != EINTR) {
            job->child = -1;
        }
    }
    ssize_t n = read((int)job->output, output, OUTPUT_BYTES - 1);
    output[n > 0 ? n : 0] = 0;
    if (job->child > 0 || n > 0 || (n < 0 && errno == EINTR)) {
        return RUNNING;
    }
    close((int)job->output);
    return job->child == 0 ? SUCCEEDED_EXIT : FAILED_EXIT;
}
#endif
