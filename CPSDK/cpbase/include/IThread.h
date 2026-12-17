/**
* @file IThread.h
* @brief Thread基类
* @details  封装了std::thread的实现, 在CPComm编程模型中, 是需要建立工作线程对象的基类\n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/6/7
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef ITHREAD_H
#define ITHREAD_H



#include "cpbase_types.h"

namespace cpdevice {
    class IThreadImpl;
    /**
    * @addtogroup 公共模块
    * @{
    */
    /**
     *  @brief Thread基类 \n
     *  封装了std::thread的实现, 在CPComm编程模型中, 是需要建立工作线程对象的基类 \n
     *  \n
     */
    class IThread {
    public:
        IThread();

        virtual ~IThread();

        /**
         * 线程启动
         */
        void start();

        /**
         * 线程停止
         */
        void stop();

        /**
         * 线程暂停
         */
        void pause();

        /**
         * 设置退出清理函数
         * @param cb
         */
        void setExitCallback(CommonCallback cb);

        /**
         * 休眠毫秒
         * @param ms 毫秒数
         */
        static void sleepMs(int ms);

        /**
         * 休眠微秒
         * @param us 微秒数
         */
        static void sleepUs(int us);

        /**
         * 休眠纳秒
         * @param ns 纳秒数
         */
        static void sleepNs(int ns);

        /**
         * 获取线程id
         * @return 线程id
         */
        static Tid getTid();

    protected:
        /**
         * 工作looping
         */
        virtual void workingLoop() = 0;

        /**
         * 退出清理工作
         */
        void doExit();

        /**
         * 线程独立运行
         */
        void detach();

        bool isWorking();
        void setIsWorking(bool w);
        bool isPaused();
        void setPause(bool p);
    private:
        /**
         * 线程工作函数
         */
        void doWork();

    protected:
        IThreadImpl * mThrdImpl;
        volatile bool mIsDestory{false};
    };
    /**
     * @}
     */
}
#endif //ITHREAD_H
