/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    Gpio
 * Author:      linx
 * Date:        2023/9/5 16:23
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/9/5    v1.0.0      Gpio
 */

#ifndef CPSDK_GPIO_H
#define CPSDK_GPIO_H
#include "CppBase.h"
#include "Singleton.h"
namespace cpdevice {
    class GpioImpl;

//    Gpio* pGpio = Singleton<Gpio>::getInstance();
//    pGpio->set();
//    Singleton<Gpio>::release();
    class Gpio final : public Singleton<Gpio>, virtual public CppBase {
    public:
        virtual ~Gpio();

        int set(const char *path, int value);

        int get(const char *path);

    private:
        Gpio();

    public:
        static const int ERR_NOT_SUPORRT;
        static const int ERR_OPEN_FAIL;

    private:
        GpioImpl* mImpl;
        friend class Singleton<Gpio>;
    };
}

#endif //CPSDK_GPIO_H
