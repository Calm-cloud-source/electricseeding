/**
* @file SpiPort.h
* @brief SpiPort端口
* @details SPIRNG1/SPRING2/TANK2/APOLLO2 等项目具备此类端口 \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/5/29
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef SPI_H
#define SPI_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Port.h"

namespace cpdevice {
    class SpiPortImpl;
    /**
     * @addtogroup 端口
     * @{
     */
    /**
     *  @brief SpiPort端口 \n
     *    SPIRNG1/SPRING2/TANK2/APOLLO2 等项目具备此类端口 \n
     *    \n
     */
    class SpiPort final : public Port {
    public:
        /**
         * SpiPort构造函数
         * @param[in] node            SPI驱动节点
         * @param[in] dataIndicateIO  数据IO指示器, 用于mcu通知soc是否有数据的io指示器,高电平为有数据
         * @param[in] clearBuffer     是否在初始化时丢弃mcu缓存数据,默认为true
         * @throws CPBusException     总线异常,一般是总线无法打开与配置异常等问题
         */
        SpiPort(const char *node, const char *dataIndicateIO, bool clearBuffer = true) noexcept(false);

        ~SpiPort();

        /**
         * @brief 发送数据
         * @param[in] buffer 数据缓冲区首地址
         * @param[in] size   数据缓冲区长度
         */
        void send(const u_char *buffer, int size);

        /**
         * 获取端口接收数据次数
         * @return 
         */
        int getReceiveCount() override;


        const std::string & getType() const;
    protected:
        void workingLoop();

    private:
        void dumpInfo(const char *caller);

        /**
         * 数据缓存队列的消费者线程工作函数
         */
        void callbackLoop();

        /**
         * 判断底层驱动是否有数据
         * @return
         */
        bool hasData();

        /**
         * 清楚SPI从设备数据缓存
         */
        void doDropTransfer();

        bool isRxEmptyData();

    private:
        SpiPortImpl * mImpl;
    };
    /**
    * @}
    */
}
#endif //SPI_H
