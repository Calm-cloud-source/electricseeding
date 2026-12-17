/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    CPSDKExcpetion
 * Author:      linx
 * Date:        2023/10/18 13:51
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/10/18    v1.0.0      CPSDKExcpetion
 */

#ifndef CPSDK_CPSDKEXCEPTION_H
#define CPSDK_CPSDKEXCEPTION_H
#include <exception>
#include <cstring>
#include <algorithm>

#ifndef _MSC_VER
#define NOEXCEPT noexcept
#else
#define NOEXCEPT
#endif



namespace cpdevice {
    /**
    * @addtogroup 异常
    * @brief 异常\n
    *      CPSDK运行过程中产生的异常问题 \n
    *       \n
    * @{
    */
    /**
    * @brief CPSDK异常 \n
    *  com.cpdevice.cpbase.CPSDKException uses a dynamically-allocated internal c-string for what() \n
    *  \n
    */
    class CPSDKException : public std::exception {
    public:
        /**
         * @brief 构造函数
         * @param[in] text CPMedia异常信息
         */
        explicit CPSDKException(const char *text) {
            size_t copy_len = std::min(std::strlen(text), sizeof(text_) - 1);
            std::strncpy(text_, text, copy_len);
            text_[copy_len] = '\0';  // 强制终止
        }

        virtual ~CPSDKException() NOEXCEPT {
        }

        // 深拷贝构造函数
        CPSDKException(const CPSDKException& other) 
            : std::exception(other)  // 正确拷贝基类部分
        {
            std::strncpy(text_, other.text_, sizeof(text_));
            text_[sizeof(text_)-1] = '\0';  // 防御性终止
        }

        // 建议补充拷贝赋值运算符（Rule of Three）
        CPSDKException& operator=(const CPSDKException& other) {
            if (this != &other) {
                std::exception::operator=(other);  // 基类赋值
                std::strncpy(text_, other.text_, sizeof(text_));
                text_[sizeof(text_)-1] = '\0';
            }
            return *this;
        }

        /**
         * 获取CPMedia异常信息
         * @return CPMedia异常信息
         */
        const char *what() const NOEXCEPT override { return text_; }

    private:
        char text_[256];
    };
    /**
    * @}
    */
};
#endif //CPSDK_CPSDKEXCEPTION_H
