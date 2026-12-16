#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <SDL3/SDL.h>

#include "android.h"
#include "rt.h"

char android_lib_dir[1024];

void android_init(void)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID prepare = (*env)->GetMethodID(env, cls, "prepareFiles", "()Ljava/lang/String;");
    jstring dir = (*env)->CallObjectMethod(env, activity, prepare);
    const char *path = SDL_GetAndroidInternalStoragePath();
    if (!dir || !path || chdir(path))
        fatal("Cannot prepare the compiler in internal storage. Check free space and reopen the app.");
    const char *s = (*env)->GetStringUTFChars(env, dir, NULL);
    snprintf(android_lib_dir, sizeof android_lib_dir, "%s", s);
    (*env)->ReleaseStringUTFChars(env, dir, s);
    (*env)->DeleteLocalRef(env, dir);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
}

void android_pick(bool installer, const char *stage)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID pick = (*env)->GetMethodID(env, cls, "pick", "(ZLjava/lang/String;)V");
    jstring path = (*env)->NewStringUTF(env, stage);
    (*env)->CallVoidMethod(env, activity, pick, (jboolean)installer, path);
    (*env)->DeleteLocalRef(env, path);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
}

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered4_ResettleredActivity_selected(
    JNIEnv *env, jclass cls, jstring path, jstring error)
{
    const char *p = path ? (*env)->GetStringUTFChars(env, path, NULL) : NULL;
    const char *e = error ? (*env)->GetStringUTFChars(env, error, NULL) : NULL;
    android_selected(p, e);
    if (p)
        (*env)->ReleaseStringUTFChars(env, path, p);
    if (e)
        (*env)->ReleaseStringUTFChars(env, error, e);
}

static bool call_bool(const char *name)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass cls = (*env)->GetObjectClass(env, activity);
    jboolean r = (*env)->CallBooleanMethod(env, activity, (*env)->GetMethodID(env, cls, name, "()Z"));
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return r;
}

static void call_void(const char *name)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass cls = (*env)->GetObjectClass(env, activity);
    (*env)->CallVoidMethod(env, activity, (*env)->GetMethodID(env, cls, name, "()V"));
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
}

bool android_data_access(void) { return call_bool("hasAccess"); }
void android_ask_access(void) { call_void("askAccess"); }
void android_pick_data(void) { call_void("pickDataFolder"); }

void android_default_data_folder(char *out, size_t n)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass cls = (*env)->GetObjectClass(env, activity);
    jstring dir = (*env)->CallObjectMethod(env, activity,
                                           (*env)->GetMethodID(env, cls, "defaultDataFolder", "()Ljava/lang/String;"));
    const char *s = dir ? (*env)->GetStringUTFChars(env, dir, NULL) : NULL;
    snprintf(out, n, "%s", s ? s : "");
    if (s)
        (*env)->ReleaseStringUTFChars(env, dir, s);
    if (dir)
        (*env)->DeleteLocalRef(env, dir);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
}

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered4_ResettleredActivity_dataPicked(
    JNIEnv *env, jclass cls, jstring path, jstring error)
{
    const char *p = path ? (*env)->GetStringUTFChars(env, path, NULL) : NULL;
    const char *e = error ? (*env)->GetStringUTFChars(env, error, NULL) : NULL;
    android_data_picked(p, e);
    if (p)
        (*env)->ReleaseStringUTFChars(env, path, p);
    if (e)
        (*env)->ReleaseStringUTFChars(env, error, e);
}

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered4_ResettleredActivity_accessDone(
    JNIEnv *env, jclass cls, jboolean granted)
{
    android_access_done(granted);
}

/* in ten thousandths, set on the UI thread and read where the frame is drawn */
static SDL_AtomicInt keyboard_cover;

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered4_ResettleredActivity_keyboardChanged(
    JNIEnv *env, jclass cls, jint covered, jint height)
{
    SDL_SetAtomicInt(&keyboard_cover, height > 0 ? (int)SDL_clamp((jlong)covered * 10000 / height, 0, 10000) : 0);
}

float android_keyboard_cover(void) { return (float)SDL_GetAtomicInt(&keyboard_cover) / 10000; }

static SDL_AtomicInt cutout[4];

JNIEXPORT void JNICALL Java_io_github_fthomys_resettlered4_ResettleredActivity_cutoutChanged(
    JNIEnv *env, jclass cls, jint left, jint top, jint right, jint bottom)
{
    SDL_SetAtomicInt(&cutout[0], left);
    SDL_SetAtomicInt(&cutout[1], top);
    SDL_SetAtomicInt(&cutout[2], right);
    SDL_SetAtomicInt(&cutout[3], bottom);
}

void android_cutout(int *left, int *top, int *right, int *bottom)
{
    *left = SDL_GetAtomicInt(&cutout[0]);
    *top = SDL_GetAtomicInt(&cutout[1]);
    *right = SDL_GetAtomicInt(&cutout[2]);
    *bottom = SDL_GetAtomicInt(&cutout[3]);
}

static void pointer_file(char *out, size_t n)
{
    snprintf(out, n, "%s/data-folder.txt", SDL_GetAndroidInternalStoragePath());
}

bool android_data_folder(char *dir, size_t n)
{
    char file[1100];
    pointer_file(file, sizeof file);
    dir[0] = 0;
    FILE *f = fopen(file, "r");
    if (!f)
        return false;
    if (!fgets(dir, (int)n, f))
        dir[0] = 0;
    fclose(f);
    dir[strcspn(dir, "\r\n")] = 0;
    /* the player may keep everything in app storage, which needs no access */
    if (!strcmp(dir, SDL_GetAndroidInternalStoragePath()))
        return true;
    return dir[0] && android_data_access() && SDL_CreateDirectory(dir) && !access(dir, W_OK);
}

bool android_keep_data_folder(const char *dir)
{
    char file[1100], tmp[1200];
    pointer_file(file, sizeof file);
    snprintf(tmp, sizeof tmp, "%s.new", file);
    FILE *f = fopen(tmp, "w");
    bool ok = f && fprintf(f, "%s\n", dir) > 0;
    if (f && fclose(f))
        ok = false;
    return ok && !rename(tmp, file);
}

/* Stay in app storage: the game and its translation run from there, the
 * compiler's headers go into the translation, and main.c moves the log. */
static const char *const app_only[] = {"game", "game.new", "game.previous", "gen", "tcc", "files.txt",
                                       "version.txt", "data-folder.txt", "data-folder.txt.new",
                                       "resettlered4.lock", "resettlered4.log", "resettlered4-previous.log"};

static bool app_only_name(const char *name)
{
    for (size_t i = 0; i < sizeof app_only / sizeof *app_only; i++)
        if (!strcmp(name, app_only[i]))
            return true;
    return false;
}

static int count_files(const char *path)
{
    struct stat st;
    if (lstat(path, &st))
        return 0;
    if (!S_ISDIR(st.st_mode))
        return 1;
    int n = 0;
    DIR *d = opendir(path);
    if (!d)
        return 0;
    for (struct dirent *e; (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        char sub[2048];
        snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
        n += count_files(sub);
    }
    closedir(d);
    return n;
}

/* Saves keep their time, which the game's load list shows. */
static bool copy_file(const char *from, const char *to, const struct stat *st)
{
    char tmp[2100];
    snprintf(tmp, sizeof tmp, "%s.new", to);
    if (!SDL_CopyFile(from, tmp)) {
        remove(tmp);
        return false;
    }
    struct timespec times[2] = {st->st_atim, st->st_mtim};
    utimensat(AT_FDCWD, tmp, times, 0);
    if (rename(tmp, to)) {
        remove(tmp);
        return false;
    }
    return true;
}

/* What the new folder holds already stays, and so does its namesake here. */
static bool move_entry(const char *from, const char *to, SDL_AtomicInt *done, char *error, size_t n)
{
    struct stat st, there;
    if (lstat(from, &st)) {
        snprintf(error, n, "%s: %s", from, strerror(errno));
        return false;
    }
    bool exists = !lstat(to, &there);
    if (!S_ISDIR(st.st_mode)) {
        if (exists)
            rt_log("data folder: %s is there already, %s stays", to, from);
        else if (rename(from, to) && !(copy_file(from, to, &st) && !unlink(from))) {
            snprintf(error, n, "%s: %s", to, strerror(errno));
            return false;
        }
        SDL_AddAtomicInt(done, 1);
        return true;
    }
    if (!exists && !rename(from, to)) {
        SDL_AddAtomicInt(done, count_files(to));
        return true;
    }
    if (exists && !S_ISDIR(there.st_mode)) {
        rt_log("data folder: %s is a file, %s stays", to, from);
        SDL_AddAtomicInt(done, count_files(from));
        return true;
    }
    if (!exists && mkdir(to, 0777) && errno != EEXIST) {
        snprintf(error, n, "%s: %s", to, strerror(errno));
        return false;
    }
    DIR *d = opendir(from);
    if (!d) {
        snprintf(error, n, "%s: %s", from, strerror(errno));
        return false;
    }
    bool ok = true;
    for (struct dirent *e; ok && (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        char a[2048], b[2048];
        snprintf(a, sizeof a, "%s/%s", from, e->d_name);
        snprintf(b, sizeof b, "%s/%s", to, e->d_name);
        ok = move_entry(a, b, done, error, n);
    }
    closedir(d);
    rmdir(from);
    return ok;
}

bool android_holds_data(const char *dir)
{
    DIR *d = opendir(dir);
    bool found = false;
    for (struct dirent *e; d && !found && (e = readdir(d));)
        found = strcmp(e->d_name, ".") && strcmp(e->d_name, "..") && !app_only_name(e->d_name);
    if (d)
        closedir(d);
    return found;
}

/* empty, or a data folder of ours: never mix the player's files into it */
bool android_folder_free(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return false;
    bool ours = false, other = false;
    for (struct dirent *e; (e = readdir(d));) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        if (!strcmp(e->d_name, "resettlered4.log") || !strcmp(e->d_name, "settings.ini"))
            ours = true;
        else
            other = true;
    }
    closedir(d);
    return ours || !other;
}

bool android_move_data(const char *from, const char *to, SDL_AtomicInt *done, SDL_AtomicInt *total, char *error,
                       size_t n)
{
    if (!SDL_CreateDirectory(to)) {
        snprintf(error, n, "%s: %s", to, SDL_GetError());
        return false;
    }
    char names[256][256];
    int count = 0, files = 0;
    DIR *d = opendir(from);
    if (!d) {
        snprintf(error, n, "%s: %s", from, strerror(errno));
        return false;
    }
    for (struct dirent *e; (e = readdir(d)) && count < 256;) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || app_only_name(e->d_name))
            continue;
        snprintf(names[count], sizeof names[count], "%s", e->d_name);
        char sub[2048];
        snprintf(sub, sizeof sub, "%s/%s", from, names[count++]);
        files += count_files(sub);
    }
    closedir(d);
    SDL_SetAtomicInt(total, files);
    for (int i = 0; i < count; i++) {
        char a[2048], b[2048];
        snprintf(a, sizeof a, "%s/%s", from, names[i]);
        snprintf(b, sizeof b, "%s/%s", to, names[i]);
        if (!move_entry(a, b, done, error, n))
            return false;
    }
    return true;
}

bool android_fetch(const char *url, const char *dest, const char *accept, char *error, size_t n)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID fetch = (*env)->GetStaticMethodID(
        env, cls, "fetch", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
    jstring u = (*env)->NewStringUTF(env, url), p = (*env)->NewStringUTF(env, dest),
            a = (*env)->NewStringUTF(env, accept);
    jstring r = (*env)->CallStaticObjectMethod(env, cls, fetch, u, p, a);
    if (r) {
        const char *s = (*env)->GetStringUTFChars(env, r, NULL);
        snprintf(error, n, "%s", s);
        (*env)->ReleaseStringUTFChars(env, r, s);
        (*env)->DeleteLocalRef(env, r);
    }
    (*env)->DeleteLocalRef(env, u);
    (*env)->DeleteLocalRef(env, p);
    (*env)->DeleteLocalRef(env, a);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return !r;
}

/* SDL has no process backend on Android. Each compiler gets only the
 * packaged libraries and a writable temporary directory. */
bool android_run(const char *const *args, void (*progress)(const char *), char *error, size_t n)
{
    char ld[1100], tmp[1200];
    snprintf(ld, sizeof ld, "LD_LIBRARY_PATH=%s", android_lib_dir);
    snprintf(tmp, sizeof tmp, "TMPDIR=%s", SDL_GetAndroidInternalStoragePath());
    char *env[] = {ld, tmp, NULL};
    int fd[2];
    if (pipe2(fd, O_CLOEXEC)) {
        snprintf(error, n, "pipe: %s", strerror(errno));
        return false;
    }
    pid_t pid;
    posix_spawn_file_actions_t actions;
    int rc = posix_spawn_file_actions_init(&actions);
    if (!rc) {
        rc = posix_spawn_file_actions_adddup2(&actions, fd[1], STDOUT_FILENO);
        if (!rc)
            rc = posix_spawn_file_actions_adddup2(&actions, fd[1], STDERR_FILENO);
        if (!rc)
            rc = posix_spawn(&pid, args[0], &actions, NULL, (char *const *)args, env);
        posix_spawn_file_actions_destroy(&actions);
    }
    close(fd[1]);
    if (rc) {
        close(fd[0]);
        snprintf(error, n, "Cannot start %s: %s", args[0], strerror(rc));
        return false;
    }
    char line[1024], last[1024] = "";
    FILE *stream = fdopen(fd[0], "r");
    if (stream) {
        while (fgets(line, sizeof line, stream)) {
            line[strcspn(line, "\r\n")] = 0;
            if (!line[0])
                continue;
            rt_log("%s: %s", SDL_strrchr(args[0], '/') + 1, line);
            if (progress)
                progress(line);
            snprintf(last, sizeof last, "%s", line);
        }
        fclose(stream);
    } else {
        close(fd[0]);
    }
    int status;
    do {
        rc = waitpid(pid, &status, 0);
    } while (rc < 0 && errno == EINTR);
    if (rc == pid && WIFEXITED(status) && !WEXITSTATUS(status))
        return true;
    snprintf(error, n, "%s failed (%d): %s", args[0], rc < 0 ? -1 : status, last);
    return false;
}
