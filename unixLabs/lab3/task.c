#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

#include <mbedtls/sha1.h>

#define SHA1_LEN 20

typedef struct {
    char **items;
    size_t count;
    size_t cap;
} strvec;

static void sv_init(strvec *v) { v->items = NULL; v->count = 0; v->cap = 0; }

static void sv_push(strvec *v, const char *s) {
    if (v->count == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 16;
        v->items = realloc(v->items, v->cap * sizeof(char *));
        if (!v->items) { perror("realloc"); exit(EXIT_FAILURE); }
    }
    v->items[v->count++] = strdup(s);
    if (!v->items[v->count - 1]) { perror("strdup"); exit(EXIT_FAILURE); }
}

static void sv_free(strvec *v) {
    for (size_t i = 0; i < v->count; i++) free(v->items[i]);
    free(v->items);
    v->items = NULL; v->count = 0; v->cap = 0;
}

static void walk_dir(const char *path, strvec *out) {
    DIR *d = opendir(path);
    if (!d) { fprintf(stderr, "opendir(%s): %s\n", path, strerror(errno)); return; }

    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;

        size_t len = strlen(path) + 1 + strlen(e->d_name) + 1;
        char *full = malloc(len);
        if (!full) { perror("malloc"); exit(EXIT_FAILURE); }
        snprintf(full, len, "%s/%s", path, e->d_name);

        struct stat st;
        if (lstat(full, &st) != 0) {
            fprintf(stderr, "lstat(%s): %s\n", full, strerror(errno));
            free(full);
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            walk_dir(full, out);
        } else if (S_ISREG(st.st_mode)) {
            sv_push(out, full);
        }
        free(full);
    }
    closedir(d);
}

static int sha1_file(const char *path, unsigned char out[SHA1_LEN]) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "open(%s): %s\n", path, strerror(errno));
        return -1;
    }

    mbedtls_sha1_context ctx;
    mbedtls_sha1_init(&ctx);

    int ret = mbedtls_sha1_starts(&ctx);
    if (ret != 0) {
        fprintf(stderr, "mbedtls_sha1_starts failed: -0x%04X\n", -ret);
        mbedtls_sha1_free(&ctx);
        close(fd);
        return -1;
    }

    unsigned char buf[65536];
    ssize_t n;
    while ((n = read(fd, buf, sizeof(buf))) > 0) {
        ret = mbedtls_sha1_update(&ctx, buf, (size_t)n);
        if (ret != 0) {
            fprintf(stderr, "mbedtls_sha1_update failed: -0x%04X\n", -ret);
            mbedtls_sha1_free(&ctx);
            close(fd);
            return -1;
        }
    }
    if (n < 0) {
        fprintf(stderr, "read(%s): %s\n", path, strerror(errno));
        mbedtls_sha1_free(&ctx);
        close(fd);
        return -1;
    }

    ret = mbedtls_sha1_finish(&ctx, out);
    if (ret != 0) {
        fprintf(stderr, "mbedtls_sha1_finish failed: -0x%04X\n", -ret);
        mbedtls_sha1_free(&ctx);
        close(fd);
        return -1;
    }

    mbedtls_sha1_free(&ctx);
    close(fd);
    return 0;
}

static int hash_eq(const unsigned char *a, const unsigned char *b) {
    return memcmp(a, b, SHA1_LEN) == 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <directory>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *root = argv[1];
    struct stat st;
    if (stat(root, &st) != 0 || !S_ISDIR(st.st_mode)) {
        fprintf(stderr, "%s: not a directory\n", root);
        return EXIT_FAILURE;
    }

    strvec files; sv_init(&files);
    walk_dir(root, &files);

    size_t n = files.count;
    unsigned char (*hashes)[SHA1_LEN] = calloc(n, SHA1_LEN);
    if (!hashes) { perror("calloc"); return EXIT_FAILURE; }

    int *ok = calloc(n, sizeof(int));
    if (!ok) { perror("calloc"); return EXIT_FAILURE; }

    for (size_t i = 0; i < n; i++) {
        if (sha1_file(files.items[i], hashes[i]) == 0) ok[i] = 1;
    }

    int *processed = calloc(n, sizeof(int));
    if (!processed) { perror("calloc"); return EXIT_FAILURE; }

    size_t replaced = 0;
    for (size_t i = 0; i < n; i++) {
        if (!ok[i] || processed[i]) continue;

        processed[i] = 1; 

        for (size_t j = i + 1; j < n; j++) {
            if (!ok[j] || processed[j]) continue;
            if (!hash_eq(hashes[i], hashes[j])) continue;

            processed[j] = 1;

            if (unlink(files.items[j]) != 0) {
                fprintf(stderr, "unlink(%s): %s\n", files.items[j], strerror(errno));
                continue;
            }
            if (link(files.items[i], files.items[j]) != 0) {
                fprintf(stderr, "link(%s -> %s): %s\n",
                        files.items[j], files.items[i], strerror(errno));
                continue;
            }
            printf("replaced: %s -> %s\n", files.items[j], files.items[i]);
            replaced++;
        }
    }

    printf("Total files: %zu, replaced: %zu\n", n, replaced);

    free(processed);
    free(ok);
    free(hashes);
    sv_free(&files);
    return EXIT_SUCCESS;
}