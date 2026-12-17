/**
 * Copyright (C), 2018-2022, 深圳从平技术有限公司
 * FileName:    cpcomm.h
 * Author:      linx
 * Date:        2022/5/29 10:26
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2022/5/29    v1.0.0      cpcomm
 */
#ifndef CPLOG_H
#define CPLOG_H
#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif
#define __FILENAME__ (strrchr(__FILE__, '/') ? (strrchr(__FILE__, '/') + 1):__FILE__)

extern const int LOG_INFO;
extern const int LOG_DEBUG;
extern const int LOG_WARN;
extern const int LOG_ERROR;
extern const int LOG_FATAL;
extern const int LOG_NONE;
extern int g_log_level;

/**
 * 设置log级别
 * @param level
 */
extern void setLogLevel(int level);

/**
 * 获取log级别
 */
extern int getLogLevel();

//#ifdef __USE_ANDROID_LOG__
#include <android/log.h>
#ifndef CPSDK_TAG
#define CPSDK_TAG       "CPSDK"
#endif
//带文件名的log打印
#define  LOGF_F(fmt, args...)  do{ \
    if(g_log_level <= LOG_FATAL) { \
        __android_log_print(ANDROID_LOG_FATAL,CPSDK_TAG, "%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args); } \
        }while(0)

#define  LOGE_F(fmt, args...) do{ \
    if(g_log_level <= LOG_ERROR) { \
        __android_log_print(ANDROID_LOG_ERROR,CPSDK_TAG, "%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args); } \
        }while(0)

#define  LOGW_F(fmt, args...) do{ \
    if(g_log_level <= LOG_WARN) { \
        __android_log_print(ANDROID_LOG_WARN,CPSDK_TAG, "%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args); } \
        }while(0)

#define  LOGD_F(fmt, args...) do{ \
    if(g_log_level <= LOG_DEBUG) { \
        __android_log_print(ANDROID_LOG_DEBUG,CPSDK_TAG, "%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args); } \
        }while(0)

#define  LOGI_F(fmt, args...) do{ \
    if(g_log_level <= LOG_INFO) { \
        __android_log_print(ANDROID_LOG_INFO,CPSDK_TAG, "%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args); } \
        }while(0)

//不带文件名的log打印
#define  LOGF(fmt, args...) do{if(g_log_level <= LOG_FATAL){__android_log_print(ANDROID_LOG_FATAL,CPSDK_TAG, "%s(%d):" fmt, __FUNCTION__, __LINE__, ##args);}}while(0)
#define  LOGE(fmt, args...) do{if(g_log_level <= LOG_ERROR){__android_log_print(ANDROID_LOG_ERROR,CPSDK_TAG, "%s(%d):" fmt, __FUNCTION__, __LINE__, ##args);}}while(0)
#define  LOGW(fmt, args...) do{if(g_log_level <= LOG_WARN){__android_log_print(ANDROID_LOG_WARN,CPSDK_TAG, "%s(%d):" fmt, __FUNCTION__, __LINE__, ##args);}}while(0)
#define  LOGD(fmt, args...) do{if(g_log_level <= LOG_DEBUG){__android_log_print(ANDROID_LOG_DEBUG,CPSDK_TAG, "%s(%d):" fmt, __FUNCTION__, __LINE__, ##args);}}while(0)
#define  LOGI(fmt, args...) do{if(g_log_level <= LOG_INFO){__android_log_print(ANDROID_LOG_INFO,CPSDK_TAG, "%s(%d):" fmt, __FUNCTION__, __LINE__, ##args);}}while(0)

//#else
//#define  DBG(level, ...)  do {if (g_log_level<=level){printf(__VA_ARGS__);printf("\n");}} while (0)
//#define  LOGF_F(fmt, args...) DBG(LOG_FATAL,"FATAL:%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args)
//#define  LOGE_F(fmt, args...) DBG(LOG_ERROR,"ERROR:%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args)
//#define  LOGW_F(fmt, args...) DBG(LOG_WARN,"WARN:%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args)
//#define  LOGD_F(fmt, args...) DBG(LOG_DEBUG,"DEBUG:%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args)
//#define  LOGI_F(fmt, args...) DBG(LOG_INFO,"INFO:%s(%s,%d):" fmt, __FUNCTION__, __FILENAME__, __LINE__, ##args)
//
//
//#define  LOGF(fmt, args...) DBG(LOG_FATAL,"FATAL:%s(%d):" fmt, __FUNCTION__, __LINE__, ##args)
//#define  LOGE(fmt, args...) DBG(LOG_ERROR,"ERROR:%s(%d):" fmt, __FUNCTION__, __LINE__, ##args)
//#define  LOGW(fmt, args...) DBG(LOG_WARN,"WARN:%s(%d):" fmt, __FUNCTION__, __LINE__, ##args)
//#define  LOGD(fmt, args...) DBG(LOG_DEBUG,"DEBUG:%s(%d):" fmt, __FUNCTION__, __LINE__, ##args)
//#define  LOGI(fmt, args...) DBG(LOG_INFO,"INFO:%s(%d):" fmt, __FUNCTION__, __LINE__, ##args)
//#endif

#ifdef __cplusplus
}
#endif
#endif // CPLOG_H
