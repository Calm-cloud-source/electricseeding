/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    Singleton
 * Author:      linx
 * Date:        2023/9/5 15:44
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/9/5    v1.0.0      Singleton
 */

#ifndef CPSDK_SINGLETON_H
#define CPSDK_SINGLETON_H

#include <iostream>
#include <string>
#include <mutex>

namespace cpdevice {
    template<typename T>
    class Singleton {
    public:
         static T* getInstance() {
            std::lock_guard<std::mutex> lock(sMutex); // 加锁保证多个线程并发调用getInstance()时只会创建一个实例
            if (sInstance == nullptr) {
                sInstance = new T();
            }
            return sInstance;
        }

        static void release() {
            if (sInstance != nullptr) {
                delete sInstance;
                sInstance = nullptr;
            }
        }

    private:
        static T *sInstance;
        static std::mutex sMutex;
    protected:
        Singleton<T>() {}
    };

    template<typename T> T* Singleton<T>::sInstance = nullptr;
    template<typename T> std::mutex Singleton<T>::sMutex;
}
#endif //CPSDK_SINGLETON_H
