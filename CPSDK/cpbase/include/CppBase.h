/**
* @file CppBase.h
* @brief CPP对象基类
* @details  CPComm编程模型中, 主要对象的基类,用于与javaBase基类一对一配对\n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/6/21
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef CPSDK_CPPBASE_H
#define CPSDK_CPPBASE_H
namespace cpdevice {
    /**
    * @addtogroup 公共模块
    * @brief 公共模块\n
    *  提供框架使用的基类或基础设施 \n
    *  \n
    * @{
    */
    /**
     *  @brief CPP对象基类 \n
     *  CPComm编程模型中, 主要对象的基类,用于与javaBase基类一对一配对 \n
     *  \n
     */
    class CppBase {
    public:
        CppBase() = default;

        virtual ~CppBase() = default;

        /**
         * 是否允许该对象的调试状态
         * @param enable 使能调试状态
         */
        void setDebug(bool enable);

        /**
         * 是否处于调试状态
         * @return 调试状态
         */
        bool isDebug();

    protected:
        bool mIsDebug;
    };
    /**
    * @}
    */
}
#endif //CPSDK_CPPBASE_H
