/* See include/config.h. */
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#define MAX_KEYS 64
static struct { char key[32]; char val[192]; } entries[MAX_KEYS];
static unsigned n_entries;
static int loaded;

static const char *config_path(void) {
    const char *path = getenv("DB4A_CONF");
    return path ? path : "db4a.conf";
}

static void trim(char *s) {
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

void config_load(void) {
    if (loaded) return;
    loaded = 1;
    const char *path = config_path();
    FILE *f = fopen(path, "r");
    if (!f) return;                       /* no file is not an error */

    char line[256];
    unsigned lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char *eq = strchr(line, '=');
        if (!eq) { trim(line); if (*line) fprintf(stderr,
                   "%s:%u: ignored, expected key = value\n", path, lineno); continue; }
        *eq = 0;
        char k[32], v[192];
        /* Explicit precision, so a long line truncates quietly rather than
           tripping -Wformat-truncation. */
        snprintf(k, sizeof k, "%.*s", (int)sizeof k - 1, line);   trim(k);
        snprintf(v, sizeof v, "%.*s", (int)sizeof v - 1, eq + 1); trim(v);
        if (!*k) continue;
        for (char *p = k; *p; p++) *p = (char)tolower((unsigned char)*p);
        if (n_entries == MAX_KEYS) { fprintf(stderr, "%s: too many settings\n", path); break; }
        snprintf(entries[n_entries].key, sizeof entries[0].key, "%s", k);
        snprintf(entries[n_entries].val, sizeof entries[0].val, "%s", v);
        n_entries++;
    }
    fclose(f);
    if (n_entries) printf("config: %u setting(s) from %s\n", n_entries, path);
}

const char *cfg(const char *env_name) {
    const char *e = getenv(env_name);
    if (e) return e;                      /* the environment always wins */
    if (!loaded) config_load();
    const char *k = env_name;
    if (strncmp(k, "DB4A_", 5) == 0) k += 5;
    for (unsigned i = 0; i < n_entries; i++) {
        size_t j = 0;
        for (; k[j] && entries[i].key[j]; j++)
            if (tolower((unsigned char)k[j]) != entries[i].key[j]) break;
        if (!k[j] && !entries[i].key[j]) return entries[i].val;
    }
    return NULL;
}

int cfg_bool(const char *env_name, int dflt) {
    const char *v = cfg(env_name);
    if (!v) return dflt;
    /* `DB4A_MUTE= make play` is the shell's way of saying no, so honour it as
       one rather than as a present-and-therefore-yes. */
    if (!*v) return 0;
    static const char *const no[]  = { "0", "no",  "off", "false", NULL };
    static const char *const yes[] = { "1", "yes", "on",  "true",  NULL };
    for (unsigned i = 0; no[i];  i++) if (!strcasecmp(v, no[i]))  return 0;
    for (unsigned i = 0; yes[i]; i++) if (!strcasecmp(v, yes[i])) return 1;
    /* Neither. Say so and fall back, because silently reading a typo as yes is
       how a player ends up believing they turned something off. */
    fprintf(stderr, "%s: \"%s\" is not yes or no -- using %s\n",
            env_name, v, dflt ? "yes" : "no");
    return dflt;
}

/* Rewrite only the value in a matching assignment. Preserve indentation,
 * inline comments, line endings and any unrelated settings. */
static int write_settings(FILE *in, FILE *out, const struct cfg_change changes[]) {
    char line[4096];
    int newline = 1, seen[MAX_KEYS] = {0};
    while (in && fgets(line, sizeof line, in)) {
        newline = strchr(line, '\n') != NULL;
        if (!newline && !feof(in)) return -1;   /* refuse partial lines */
        const char *key = line + strspn(line, " \t");
        size_t len = strcspn(key, " \t=#\r\n");
        const char *eq = key + len + strspn(key + len, " \t");
        const char *tail = line;
        if (*eq == '=') {
            for (int i = 0; changes[i].key; i++) {
                if (strlen(changes[i].key) != len ||
                    strncasecmp(key, changes[i].key, len)) continue;
                seen[i] = 1;
                const char *value = eq + 1 + strspn(eq + 1, " \t");
                tail = value + strcspn(value, "#\r\n");
                while (tail > value && isspace((unsigned char)tail[-1])) tail--;
                fprintf(out, "%.*s%s", (int)(value - line), line, changes[i].value);
                break;
            }
        }
        fputs(tail, out);
    }
    if (in && ferror(in)) return -1;
    for (int i = 0; changes[i].key; i++) {
        if (seen[i]) continue;
        if (!newline) fputc('\n', out);
        fprintf(out, "%s = %s\n", changes[i].key, changes[i].value);
        newline = 1;
    }
    return ferror(out) ? -1 : 0;
}

int cfg_save(const struct cfg_change changes[]) {
    config_load();
    unsigned total = n_entries;
    for (int i = 0; changes[i].key; i++) {
        if (i >= MAX_KEYS) return -1;
        unsigned j = 0;
        while (j < n_entries && strcasecmp(entries[j].key, changes[i].key)) j++;
        if (j == n_entries && ++total > MAX_KEYS) return -1;
    }
    const char *path = config_path();
    char tmp[4096];
    if (!*path || snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return -1;
#ifndef _WIN32
    /* A DB4A_CONF override may point to a device or a symlink. Never
       replace either with a regular file when applying display settings. */
    struct stat st;
    int exists = lstat(path, &st) == 0;
    if ((exists && !S_ISREG(st.st_mode)) || (!exists && errno != ENOENT)) return -1;
#endif
    FILE *in = fopen(path, "rb");
    if (!in && errno != ENOENT) return -1;
    FILE *out = fopen(tmp, "wbx");
    if (!out) { if (in) fclose(in); return -1; }
    int ok = write_settings(in, out, changes) == 0;
    if (in) fclose(in);
    if (fclose(out)) ok = 0;
#ifdef _WIN32
    if (ok) ok = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    if (ok && exists) ok = chmod(tmp, st.st_mode & 0777) == 0;
    if (ok) ok = rename(tmp, path) == 0;
#endif
    if (!ok) { remove(tmp); return -1; }
    for (int i = 0; changes[i].key; i++) {
        unsigned j = 0;
        while (j < n_entries && strcasecmp(entries[j].key, changes[i].key)) j++;
        if (j == n_entries) n_entries++;
        snprintf(entries[j].key, sizeof entries[j].key, "%s", changes[i].key);
        snprintf(entries[j].val, sizeof entries[j].val, "%s", changes[i].value);
    }
    return 0;
}
