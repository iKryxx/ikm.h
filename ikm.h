#ifndef IKM_H
#define IKM_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif //_POSIX_C_SOURCE

#include <stddef.h>
#include <stdlib.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <stdint.h>
#include <errno.h>
#include <sys/wait.h>
#include <sys/stat.h>

typedef struct {
    const char **items;
    size_t count;
    size_t capacity;
} ikm_cmd;

typedef struct {
    char *items;
    size_t count;
    size_t capacity;
} ikm_sb;

#ifndef ikm_assert
#define ikm_assert assert
#endif // ikm_assert

#ifndef IKMDEF
#define IKMDEF
#endif // IKMDEF

#ifndef ikm_malloc
#define ikm_malloc malloc
#endif // ikm_malloc

#ifndef ikm_free
#define ikm_free free
#endif // ikm_free

#ifndef ikm_realloc
#define ikm_realloc realloc
#endif // ikm_realloc

#ifndef ikm_calloc
#define ikm_calloc calloc
#endif // ikm_calloc

#ifndef IKM_DA_INIT_CAP
#define IKM_DA_INIT_CAP 10
#endif // IKM_DA_INIT_CAP

#ifndef IKM_QUIET
#define IKM_LOG(prefix, message) printf("[%s] %s\n", prefix, message)
#else
#define IKM_LOG(prefix, message) ((void)0)
#endif // IKM_QUIET

#define IKM_TODO(message)                                                      \
  do {                                                                         \
    fprintf(stderr, "%s:%d: TODO: %s\n", __FILE__, __LINE__, message);         \
    abort();                                                                   \
} while (0)

#define ikm_da_reserve(da, expected_cap)                                       \
  do {                                                                         \
    if ((expected_cap) > (da)->capacity) {                                     \
      if ((da)->capacity == 0) {                                               \
        (da)->capacity = IKM_DA_INIT_CAP;                                      \
      }                                                                        \
      while ((expected_cap) > (da)->capacity) {                                \
        (da)->capacity *= 2;                                                   \
      }                                                                        \
      (da)->items =                                                            \
          ikm_realloc((da)->items, (da)->capacity * sizeof(*(da)->items));     \
      ikm_assert((da)->items != NULL && "OOM Error");                          \
    }                                                                          \
  } while (0)

#define ikm_da_append(da, item)                                                \
  do {                                                                         \
    ikm_da_reserve((da), (da)->count + 1);                                     \
    (da)->items[(da)->count++] = (item);                                       \
  } while (0)

#define ikm_da_append_many(da, new_items, new_count)                           \
  do {                                                                         \
    ikm_da_reserve((da), ((da)->count + (new_count)));                         \
    memcpy((da)->items + (da)->count, (new_items),                             \
           (new_count) * sizeof(*(da)->items));                                \
    (da)->count += (new_count);                                                \
} while (0)


#define ikm_da_free(da) ikm_free((da)->items)
#define ikm_da_push ikm_da_append
#define ikm_da_pop(da) (da)->items[ikm_assert((da)->count > 0), --(da)->count]

#define ikm_sb_append(sb, cstr) ikm_da_append_many(sb, cstr, strlen((cstr)))
#define ikm_sb_append_null(sb) ikm_da_append(sb, 0)
#define ikm_sb_free(sb) ikm_da_free(sb)

#define ikm_command_append(cmd, ...) ikm_da_append_many(cmd, ((const char*[]){__VA_ARGS__}), sizeof((const char*[]){__VA_ARGS__}) / sizeof(const char *))

IKMDEF void ikm_command_render(ikm_cmd *cmd, ikm_sb *out);

IKMDEF bool ikm_command_run(ikm_cmd *cmd);

// Returns 1 if output_path is missing or older than any of the inputs,
// 0 if it is up to date, and -1 on error (e.g. an input does not exist).
IKMDEF int ikm_needs_rebuild(const char *output_path, const char **input_paths, size_t input_count);
IKMDEF int ikm_needs_rebuild1(const char *output_path, const char *input_path);

// If the running binary (argv[0]) is older than source_path or ikm.h,
// recompile it and replace the current process with the new binary.
// Exits the program if anything goes wrong. Returns only if no rebuild was needed.
IKMDEF void ikm__go_rebuild_urself(char **argv, const char *source_path);

#define IKM_BUILD(argc_name, argv_name)                                        \
  int ikm__main_impl(int argc_name, char **argv_name);                         \
  int main(int argc, char **argv) {                                            \
    ikm__go_rebuild_urself(argv, __FILE__);                                    \
    return ikm__main_impl(argc, argv);                                         \
  }                                                                            \
  int ikm__main_impl(int argc_name, char **argv_name)

#endif // IKM_H

#ifdef IKM_IMPLEMENTATION

IKMDEF bool ikm_command_run(ikm_cmd *cmd) {
    ikm_assert(cmd->count != 0 && "Cannot run empty commands");
    bool ret = true;
    ikm_sb string = { 0 };
    ikm_command_render(cmd, &string);
    IKM_LOG("CMD", string.items);
    fflush(stdout);
    
    pid_t pid = fork();
    switch (pid) {
    case -1:
        perror("ikm_command_run/fork");
        ret = false;
        goto end;
    case 0: // child runs this
        ikm_da_append(cmd, NULL);
        execvp(cmd->items[0], (char * const *)cmd->items);
        perror("ikm_command_run/execvp");
        _exit(127);
    default: { // parent runs this
        int status;
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) {
                perror("ikm_command_run/waitpid");
                ret = false;
                goto end;
            }
        }

        if (WIFEXITED(status)) {
            if (WEXITSTATUS(status) != 0) {
              fprintf(stderr,
                      "[CMD] command '%s' exited with non-zero code %d\n",
                      string.items, WEXITSTATUS(status));
            }
            ret = WEXITSTATUS(status) == 0;
            goto end;
        } else if (WIFSIGNALED(status)) {
            fprintf(stderr, "[CMD] command '%s' was killed by signal %d (%s)\n",
                    string.items, WTERMSIG(status), strsignal(WTERMSIG(status)));
            ret = false;
            goto end;
        }
    }
    }

end:
    ikm_sb_free(&string);
    return ret;
}

IKMDEF void ikm_command_render(ikm_cmd *cmd, ikm_sb *out) {
    ikm_assert(cmd != NULL     && "Must pass a valid command structure");
    ikm_assert(cmd->count != 0 && "Cannot run empty commands");
    ikm_assert(out != NULL     && "Must pass a valid string builder");

    for (size_t i = 0; i < cmd->count; i++) {
        ikm_sb_append(out, cmd->items[i]);
        if (i < cmd->count - 1)
            ikm_da_append(out, ' ');
    }

    ikm_sb_append_null(out);
}

IKMDEF int ikm_needs_rebuild(const char *output_path, const char **input_paths, size_t input_count) {
    struct stat st;
    if (stat(output_path, &st) < 0) {
        if (errno == ENOENT) return 1; // output does not exist yet
        fprintf(stderr, "[ERROR] could not stat '%s': %s\n", output_path, strerror(errno));
        return -1;
    }
    struct timespec output_time = st.st_mtim;

    for (size_t i = 0; i < input_count; i++) {
        if (stat(input_paths[i], &st) < 0) {
            fprintf(stderr, "[ERROR] could not stat '%s': %s\n", input_paths[i], strerror(errno));
            return -1;
        }
        if (st.st_mtim.tv_sec > output_time.tv_sec ||
            (st.st_mtim.tv_sec == output_time.tv_sec &&
             st.st_mtim.tv_nsec > output_time.tv_nsec)) {
            return 1;
        }
    }

    return 0;
}

IKMDEF int ikm_needs_rebuild1(const char *output_path, const char *input_path) {
    return ikm_needs_rebuild(output_path, &input_path, 1);
}

IKMDEF void ikm__go_rebuild_urself(char **argv, const char *source_path) {
    const char *binary_path = argv[0];
    const char *inputs[] = { source_path, "ikm.h" };

    int rebuild = ikm_needs_rebuild(binary_path, inputs, sizeof(inputs) / sizeof(inputs[0]));
    if (rebuild < 0) exit(1);
    if (rebuild == 0) return;

    // Move the running binary out of the way instead of overwriting it.
    ikm_sb old_path = {0};
    ikm_sb_append(&old_path, binary_path);
    ikm_sb_append(&old_path, ".old");
    ikm_sb_append_null(&old_path);

    if (rename(binary_path, old_path.items) < 0) {
        fprintf(stderr, "[ERROR] could not rename '%s' to '%s': %s\n",
                binary_path, old_path.items, strerror(errno));
        exit(1);
    }

    ikm_cmd cmd = {0};
    ikm_command_append(&cmd, "gcc", "-o", binary_path, source_path);
    bool ok = ikm_command_run(&cmd);
    ikm_da_free(&cmd);

    if (!ok) {
        // Restore the old binary so we never end up without one.
        if (rename(old_path.items, binary_path) < 0) {
            fprintf(stderr, "[ERROR] could not restore '%s' from '%s': %s\n",
                    binary_path, old_path.items, strerror(errno));
        }
        ikm_sb_free(&old_path);
        exit(1);
    }
    ikm_sb_free(&old_path);

    // Replace this process with the freshly built binary, same arguments.
    execv(binary_path, argv);
    fprintf(stderr, "[ERROR] could not exec '%s': %s\n", binary_path, strerror(errno));
    exit(1);
}

#endif // IKM_IMPLEMENTATION

#ifdef IKM_STRIP_PREFIXES

typedef ikm_cmd Cmd;
typedef ikm_sb Sb;
#define LOG             IKM_LOG
#define TODO            IKM_TODO
#define da_reserve      ikm_da_reserve
#define da_append       ikm_da_append
#define da_append_many  ikm_da_append_many
#define da_free         ikm_da_free
#define da_push         ikm_da_push
#define da_pop          ikm_da_pop
#define sb_append       ikm_sb_append
#define sb_append_null  ikm_sb_append_null
#define sb_free         ikm_sb_free
#define command_append  ikm_command_append
#define command_render  ikm_command_render
#define command_run     ikm_command_run
#define needs_rebuild   ikm_needs_rebuild
#define needs_rebuild1  ikm_needs_rebuild1

#endif // IKM_STRIP_PREFIXES
