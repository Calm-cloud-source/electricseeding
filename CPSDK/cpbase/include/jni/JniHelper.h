/**
 * Copyright (C), 2018-2022, 深圳从平技术有限公司
 * FileName:    JniHelper
 * Author:      linx
 * Date:        2022/6/7 11:53
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2022/6/20    v1.0.0      JniHelper
 */
#ifndef __JNI_HELPER__
#define __JNI_HELPER__
#include <jni.h>

#include <string>

#define NELEM(arg)  sizeof(arg)/sizeof(JNINativeMethod)

jobject bindJavaCppObject(JNIEnv *env, jobject jobj, jclass jcls, jlong cppObjId);

void getJavaVM(JNIEnv *env);

void attachCurrentThreadJNIEnv(JNIEnv **ppEnv);

void detachCurrentThreadJNIEnv();

jstring char2Jstring(JNIEnv *env, const char *cstr);

const char *jstring2Char(JNIEnv *env, jstring jstr);

void releaseChar(JNIEnv *env, jstring jstr, const char * cstr);

std::string jstring2string(JNIEnv* env, jstring jstr);

int jniRegisterNativeMethods(JNIEnv* env, const char* className,
                             const JNINativeMethod* methods, int methodNum);

#endif