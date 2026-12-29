// <documents> on Android: the externs Eskiu calls, into EskiuDocuments (Java) through JNI.
#include <jni.h>
#include "ui_native.h"

static jclass documents_class(JNIEnv *env, jmethodID *method, const char *name, const char *signature) {
    jclass type = ui_find_class("org.eskiu.documents.EskiuDocuments");
    *method = type ? (*env)->GetStaticMethodID(env, type, name, signature) : NULL;
    return type;
}

// A string of standard UTF-8 (NewStringUTF takes Java's own form, which has no emoji).
static jbyteArray bytes(JNIEnv *env, const char *data, long long length) {
    jbyteArray out = (*env)->NewByteArray(env, (jsize)length);
    if (out) (*env)->SetByteArrayRegion(env, out, 0, (jsize)length, (const jbyte *)data);
    return out;
}

static long long length_of(const char *text) {
    long long n = 0;
    while (text[n]) n++;
    return n;
}

void documents_native_open(int request, const char *types, int multiple) {
    JNIEnv *env = ui_jni_env();
    jmethodID method;
    jclass type = documents_class(env, &method, "open", "(ILjava/lang/String;Z)V");
    if (!method) return;
    jstring list = (*env)->NewStringUTF(env, types);
    (*env)->CallStaticVoidMethod(env, type, method, request, list, multiple ? JNI_TRUE : JNI_FALSE);
    (*env)->DeleteLocalRef(env, list);
    (*env)->DeleteLocalRef(env, type);
}

void documents_native_save(int request, const char *name, const char *mime, const unsigned char *data, int length) {
    JNIEnv *env = ui_jni_env();
    jmethodID method;
    jclass type = documents_class(env, &method, "save", "(I[BLjava/lang/String;[B)V");
    if (!method) return;
    jbyteArray title = bytes(env, name, length_of(name));
    jstring kind = (*env)->NewStringUTF(env, mime);
    jbyteArray content = bytes(env, (const char *)data, length);
    // Too large for Java's memory: save() answers that it failed.
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->CallStaticVoidMethod(env, type, method, request, title, kind, content);
    if (content) (*env)->DeleteLocalRef(env, content);
    (*env)->DeleteLocalRef(env, kind);
    (*env)->DeleteLocalRef(env, title);
    (*env)->DeleteLocalRef(env, type);
}
