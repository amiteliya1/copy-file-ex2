// copy_my.c
// Copy File using Linux System Calls only (WSL / Ubuntu)

#include <unistd.h>     // read, write, close
#include <fcntl.h>      // open, O_*
#include <sys/stat.h>   // stat
#include <errno.h>      // errno
#include <string.h>     // strlen
#include <stdlib.h>     // exit

#define BUF_SIZE 8192   // 8KB buffer (efficient: fewer syscalls)

// ---------- helper: write string to a fd ----------
static void write_str(int fd, const char *s) {
    if (!s) return;
    write(fd, s, (int)strlen(s));
}

// ---------- helper: print error to stderr (without perror/printf) ----------
static void write_errno_msg(const char *prefix) {
    // strerror is from libc but not file I/O; allowed typically.
    // If your lecturer forbids strerror too, tell me and I'll replace it.
    write_str(STDERR_FILENO, prefix);
    write_str(STDERR_FILENO, ": ");
    write_str(STDERR_FILENO, strerror(errno));
    write_str(STDERR_FILENO, "\n");
}

// ---------- helper: ask overwrite (read from stdin) ----------
static int ask_overwrite(const char *dest) {
    char msg[512];
    // Build message without sprintf (avoid stdio). We'll do simple writes.
    write_str(STDOUT_FILENO, "קובץ היעד '");
    write_str(STDOUT_FILENO, dest);
    write_str(STDOUT_FILENO, "' כבר קיים. העתקה תמחק את תוכנו.\n");
    while (1) {
        write_str(STDOUT_FILENO, "האם ברצונך להמשיך? (n/y) ");

        char c;
        ssize_t r = read(STDIN_FILENO, &c, 1);
        if (r <= 0) {
            write_errno_msg("read() failed while waiting for user input");
            return 0; // treat as "no"
        }

        // Consume rest of line if user typed more than one char
        if (c != '\n') {
            char dump;
            while (read(STDIN_FILENO, &dump, 1) > 0 && dump != '\n') {}
        }

        if (c == 'y' || c == 'Y') return 1;
        if (c == 'n' || c == 'N') return 0;

        write_str(STDOUT_FILENO, "אנא הקלד y או n בלבד.\n");
    }
}

int main(int argc, char *argv[]) {
    // 1) Validate args: program + 2 args => argc == 3
    if (argc != 3) {
        write_str(STDERR_FILENO, "Usage: ./copy_my <source_file> <destination_file>\n");
        return 1;
    }

    const char *src_path = argv[1];
    const char *dst_path = argv[2];

    // 2) Check source exists + readable (access syscall)
    if (access(src_path, F_OK) != 0) {
        write_str(STDERR_FILENO, "Error: Source file does not exist.\n");
        return 1;
    }
    if (access(src_path, R_OK) != 0) {
        write_str(STDERR_FILENO, "Error: No read permission for source file.\n");
        return 1;
    }

    // 3) If destination exists -> ask overwrite
    int dst_exists = (access(dst_path, F_OK) == 0);
    if (dst_exists) {
        int yes = ask_overwrite(dst_path);
        if (!yes) {
            write_str(STDOUT_FILENO, "ההעתקה בוטלה לבקשת המשתמש.\n");
            return 0;
        }
    }

    // 4) Open source for reading
    int fd_src = open(src_path, O_RDONLY);
    if (fd_src < 0) {
        write_errno_msg("open(source) failed");
        return 1;
    }

    // 5) Open destination for writing (create if not exist, truncate if exist)
    int fd_dst = open(dst_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd_dst < 0) {
        write_errno_msg("open(destination) failed");
        close(fd_src);
        return 1;
    }

    // 6) Copy loop: read chunks, write full chunk
    char buf[BUF_SIZE];
    while (1) {
        ssize_t n = read(fd_src, buf, BUF_SIZE);
        if (n < 0) {
            write_errno_msg("read() failed");
            close(fd_src);
            close(fd_dst);
            return 1;
        }
        if (n == 0) break; // EOF

        ssize_t total_written = 0;
        while (total_written < n) {
            ssize_t w = write(fd_dst, buf + total_written, (size_t)(n - total_written));
            if (w < 0) {
                write_errno_msg("write() failed");
                close(fd_src);
                close(fd_dst);
                return 1;
            }
            total_written += w;
        }
    }

    // 7) Close files
    if (close(fd_src) < 0) {
        write_errno_msg("close(source) failed");
        // continue
    }
    if (close(fd_dst) < 0) {
        write_errno_msg("close(destination) failed");
        return 1;
    }

    return 0;
}


