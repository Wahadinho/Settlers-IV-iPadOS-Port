#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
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
