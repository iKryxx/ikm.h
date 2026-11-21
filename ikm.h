#ifndef IKM_H
#define IKM_H

#ifndef _POSIX_C_SOURCE
#define _POSIC_C_SOURCE 200809L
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

#endif // IKM_STRIP_PREFIXES
