// TODO: Consider if and what standard this should conform to, as it would be
// practical to rely to somewhat of a standard because a compiler is not
// enforced.
// TODO: Cross compatibility, removal of _POSIX_C_SOURCE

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
#include <dirent.h>
#include <time.h>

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

typedef ikm_cmd ikm_file_paths;
typedef ikm_cmd ikm_strings;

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
#define IKM_LOGF(prefix, fmt, ...) printf("[%s] " fmt "\n", prefix, __VA_ARGS__)
#else
#define IKM_LOG(prefix, message) ((void)0)
#define IKM_LOGF(prefix, fmt,  ...) ((void)0)
#endif // IKM_QUIET

#define IKM_TODO(message)                                                      \
  do {                                                                         \
    fprintf(stderr, "%s:%d: TODO: %s\n", __FILE__, __LINE__, message);         \
    abort();                                                                   \
} while (0)


#define IKM_MEASURE(fn)                                                        \
    do {                                                                       \
        struct timespec ikm__start, ikm__end;                                  \
        clock_gettime(CLOCK_MONOTONIC, &ikm__start);                           \
        fn;                                                                    \
        clock_gettime(CLOCK_MONOTONIC, &ikm__end);                             \
        double ikm__elapsed = (ikm__end.tv_sec - ikm__start.tv_sec) * 1e9 +    \
                              (ikm__end.tv_nsec - ikm__start.tv_nsec);         \
        IKM_LOGF("LOG", "%s took %fns", #fn, ikm__elapsed);                    \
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
#define ikm_da_free_deep(da)                                                   \
  do {                                                                         \
    while ((da)->count--) {                                                    \
      ikm_free((void *)(da)->items[(da)->count]);                              \
    }                                                                          \
    ikm_da_free((da));                                                         \
} while (0)
#define ikm_da_push ikm_da_append
#define ikm_da_pop(da) (da)->items[ikm_assert((da)->count > 0), --(da)->count]
#define ikm_da_remove_unordered(da, i)                                         \
  do {                                                                         \
    size_t j = (i);                                                            \
    ikm_assert(j < (da)->count);                                               \
    (da)->items[j] = (da)->items[--(da)->count];                               \
} while (0)

#define ikm_da_foreach(Type, it, da)                                           \
  for (Type *it = (da)->items; it < (da)->items + (da)->count; ++it)


IKMDEF bool ikm_da_has(ikm_file_paths *da, const char *key);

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
IKMDEF bool ikm_read_entire_file(const char *path, ikm_sb *out);
IKMDEF bool ikm_get_dependencies(const char *o_file, ikm_sb *sb, ikm_file_paths *out);
// Allocated on the heap, needs free() afterwards
IKMDEF char* ikm_swap_ext(const char *in, const char *new_ext);
// Returns true if the string [in] has a suffix [ext]
IKMDEF const char* ikm_has_ext(const char *in, const  char *ext);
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

// Appends the names of all entries in `path` (except "." and "..") to `out`.
// Each name is heap allocated; free them with ikm_free when done or run
// ikm_free_deep on out.
// Returns false if the directory could not be opened.
IKMDEF bool ikm_read_entire_dir(const char *path, ikm_file_paths *out);

// Removes (and frees) every path from `out` that does not pass `filter`.
// Filters are applied in order and the last one whose pattern matches decides.
// A leading '-' excludes, a leading '+' (or no sign) includes. '*' is a wildcard.
// Returns `out`.
IKMDEF ikm_file_paths *ikm__file_paths_filter(ikm_file_paths *out, const ikm_strings *filter);

// Usage: ikm_file_paths_filter(&paths, "+*.c", "-ikm.c", "+*.h");
#define ikm_file_paths_filter(out, ...)                                        \
  ikm__file_paths_filter((out),                                                \
                         &(ikm_strings){                                       \
                             .items = (const char *[]){__VA_ARGS__},           \
                             .count = sizeof((const char *[]){__VA_ARGS__}) /  \
                                      sizeof(const char *),                    \
                             .capacity = 0,                                    \
})

#endif // IKM_H

#if defined(IKM_IMPLEMENTATION) && !defined(IKM__IMPLEMENTATION_DONE)
#define IKM__IMPLEMENTATION_DONE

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

IKMDEF bool ikm_da_has(ikm_file_paths *da, const char *key) {
    ikm_da_foreach(const char *, item, da) {
        if (strcmp(*item, key) == 0) return true;
    }
    return false;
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

IKMDEF char *ikm_swap_ext(const char *in, const char *new_ext) {
    if (!in)
        return NULL;
    
    const char *dot = strrchr(in, '.');
    if (!dot) dot = in + strlen(in);
    size_t size = (size_t)(dot - in) + strlen(new_ext);
    char *ret = ikm_calloc(1, size + 1);

    sprintf(ret, "%.*s%s", (int)(dot - in), in, new_ext);
    return ret;
}

IKMDEF bool ikm_read_entire_file(const char *path, ikm_sb *out) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;

    char buf[4096];
    size_t n;
    bool ok = true;

    while ((n = fread(buf, 1, sizeof(buf) - 1, f)) > 0) {
        buf[n] = '\0';
        ikm_da_append_many(out, buf, n);
    }

    if (ferror(f))
        ok = false;

    fclose(f);
    return ok;
    
}

IKMDEF bool ikm_get_dependencies(const char *o_file, ikm_sb *sb, ikm_file_paths *out) {
    char *d_file = ikm_swap_ext(o_file, ".d");
    if (!ikm_read_entire_file(d_file, sb)) {
        ikm_free(d_file);
        return false;
    }
    if (sb->count == '\0' || sb->items[sb->count - 1] != '\0') ikm_sb_append_null(sb);

    char *r = sb->items, *w = sb->items; // read/write cursors
    const char *tok = NULL;
    
    while (*r && !(*r == ':' && (r[1] == ' ' || r[1] == '\t' || r[1] == '\n' || r[1] == '\0')))
        r++;
    
    if (*r == ':')
        r++;

    for (;; r++) {
        bool cont = (*r == '\\' && r[1] == '\n'); // line continuation
        bool end = (*r == '\0' || *r == '\n');

        if (cont || end || *r == ' ' || *r == '\t') {
            if (tok) {
                *w++ = '\0';
                ikm_da_append(out, tok);
                tok = NULL;
            }
            if (end)
                return true;
            if (cont)
                r++;
            continue;
        }
        if (!tok)
            tok = w;
        if (*r == '\\' && (r[1] == ' ' || r[1] == '#'))
            r++; // unescape \<space> and \#
        else if (*r == '$' && r[1] == '$')
            r++; // unescape $$
        *w++ = *r;
    }
    return true;
}

IKMDEF const char *ikm_has_ext(const char *in, const char *ext) {
    if (!in)
        return NULL;

    const char *in_ext = in + strlen(in) - strlen(ext);
    ikm_assert(in_ext > in && "strlen(in) must be longer than strlen(ext)");
    return strcmp(in_ext, ext) == 0 ? in_ext : NULL;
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

IKMDEF bool ikm_read_entire_dir(const char *path, ikm_file_paths *out) {
    struct dirent *de;

    DIR *dr = opendir(path);
    if (dr == NULL)
        return false;

    while ((de = readdir(dr)) != NULL) {
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;
        size_t size = strlen(de->d_name) + 1; // include the null terminator
        char *new = ikm_malloc(size);
        ikm_assert(new != NULL && "OOM Error");
        memcpy(new, de->d_name, size);
        ikm_da_append(out, new);
    }
    closedir(dr);
    return true;
}

static bool ikm__wildcard_match(const char *pattern, const char *str) {
    const char *star = NULL; // last '*' seen in pattern
    const char *resume = NULL; // str position to retry from after backtrack

    while (*str) {
        if (*pattern == '*') {
            star = pattern++; // record star, first try matching zero chars
            resume = str;
        } else if (*pattern == *str) {
            pattern++; // literal match, advance both (filter == "file.c")
            str++;
        } else if (star) {
            pattern = star + 1; // backtrack: star swallows one more char
            str = ++resume;
        } else {
            return false; // mismatch and nothing to backtrack to
        }
    }

    while (*pattern == '*') // trailing stars match the empty remainder
        pattern++;

    return *pattern == '\0'; // match only if the pattern is fully consumed
}

// Filters are applied in order; the last filter whose pattern matches decides.
// A leading '-' excludes, a leading '+' (or no sign) includes.
static bool ikm__match_file(const char *path, const ikm_strings *filter) {
    bool match = false;
    for (size_t i = 0; i < filter->count; i++) {
        const char *cur = filter->items[i];
        // We check against '-' instead of '+' because '+' is implicit
        bool include = *cur != '-';
        if (*cur == '+' || *cur == '-')
            cur++;
        if (ikm__wildcard_match(cur, path))
            match = include;
    }
    return match;
}

IKMDEF ikm_file_paths *ikm__file_paths_filter(ikm_file_paths *out, const ikm_strings *filter) {
    // Walk backwards so removing an element never skips one we haven't checked yet
    for (size_t i = out->count; i > 0; i--) {
        const char *cur = out->items[i - 1];
        if (!ikm__match_file(cur, filter)) {
            ikm_free((char*)cur);
            ikm_da_remove_unordered(out, i - 1);
        }
    }
    return out;
}

#endif // IKM_IMPLEMENTATION

#ifdef IKM_STRIP_PREFIXES

typedef ikm_cmd Cmd;
typedef ikm_sb Sb;
typedef ikm_file_paths File_Paths;
typedef ikm_strings Strings;
#define LOG                 IKM_LOG
#define LOGF                IKM_LOGF
#define TODO                IKM_TODO
#define MEASURE             IKM_MEASURE
#define BUILD               IKM_BUILD
#define da_reserve          ikm_da_reserve
#define da_append           ikm_da_append
#define da_append_many      ikm_da_append_many
#define da_free             ikm_da_free
#define da_free_deep        ikm_da_free_deep
#define da_push             ikm_da_push
#define da_pop              ikm_da_pop
#define da_remove_unordered ikm_da_remove_unordered
#define da_foreach          ikm_da_foreach
#define da_has              ikm_da_has
#define sb_append           ikm_sb_append
#define sb_append_null      ikm_sb_append_null
#define sb_free             ikm_sb_free
#define command_append      ikm_command_append
#define command_render      ikm_command_render
#define command_run         ikm_command_run
#define needs_rebuild       ikm_needs_rebuild
#define needs_rebuild1      ikm_needs_rebuild1
#define read_entire_file    ikm_read_entire_file
#define get_dependencies    ikm_get_dependencies
#define swap_ext            ikm_swap_ext
#define has_ext             ikm_has_ext
#define read_entire_dir     ikm_read_entire_dir
#define file_paths_filter   ikm_file_paths_filter

#endif // IKM_STRIP_PREFIXES


/** CHANGELOG
    11-26-2026 - LOGF, MEASURE, da_foreach macros, full incremental compilation support.
 */
