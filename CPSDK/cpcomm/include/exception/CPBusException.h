/**
* @file CPBusException.h
* @brief IO异常
* @details IO异常 \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/9/17
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef CPSDK_CPBUSEXCEPTION_H
#define CPSDK_CPBUSEXCEPTION_H

#include "CPSDKException.h"


namespace cpdevice {
    /**
    * @addtogroup 异常
    * @brief 异常\n
    *      高速总线运行过程中产生的异常问题 \n
    *       \n
    * @{
    */
    /**
    * @brief CPBus异常 \n
    *  CPBusException uses a dynamically-allocated internal c-string for what() \n
    *  \n
    */
    class CPBusException : public CPSDKException {
    public:
        explicit CPBusException(const char *text) : CPSDKException(text) {}
    };
    /**
    * @}
    */
};

#endif //CPSDK_CPBUSEXCEPTION_H
