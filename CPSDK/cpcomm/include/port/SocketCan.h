/**
* @file SocketCan.h
* @brief SocketCan端口
* @details tank2, apollo2 等rk3568项目具备此类端口 \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/5/29
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef SOCKETCAN_H
#define SOCKETCAN_H
#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Port.h"

namespace cpdevice {
    class SocketCanImpl;
    /**
    * @addtogroup 端口
    * @{
    */
    /**
     *  @brief SocketCan端口 \n
     *    tank2, apollo2 等rk3568项目具备此类端口 \n
     *    \n
     */
    class SocketCan final : public Port {
    public:
        /**
         * SocketCan构造函数
         * @param[in] node            socket can驱动节点, ifconfig -a 查询节点,can0,can1...
         * @param[in] bitrate         can波特率
         * @param[in] dbitrate        can数据波特率,用于canfd, isCanfd为true时有效
         * @param[in] isCanfd         是否为canfd
         * @throws CPBusException     总线异常,一般是总线无法打开与配置异常等问题
         */
        SocketCan(const char *node, u_int bitrate, u_int dbitrate, bool isCanfd) noexcept(false);

        ~SocketCan();

        /**
         * @brief 发送数据
         * @param[in] buffer 数据缓冲区首地址
         * @param[in] size   数据缓冲区长度
         */
        void send(const u_char *buffer, int size);


        /**
         * @brief 设置socketcan波特率
         * @param bitrate        低波特率,仲裁段波特率
         * @param dbitrate       高波特率,数据波特率,CANFD模式下有效
         * @param sample_point   仲裁段采样点
         * @param dsample_point  数据段采样点,CANFD模式下有效
         */
        void setBitrate(u_int bitrate, u_int dbitrate, u_int sample_point = 800,
                        u_int dsample_point = 800);


        /**
         * @brief 设置仅监听模式
         */
        void setListenOnlyMode();

        /**
         * @brief 设置socketcan在bus-off状态下尝试自动恢复的时间
         * @param ms 毫秒
         *      - 0 禁用自动恢复功能
         *      - 其它值     尝试自动恢复的时间值 
         */
        void setRestartMs(u_int ms);

        /**
         * 是否是CANFD模式
         * @return
         */
        bool isCanfd();

        const std::string & getType() const;

    protected:
        void workingLoop();

    private:
        void readingLoop();

        void callbackLoop();

    private:
        SocketCanImpl* mImpl;
        friend class SocketCanProtocol;
    };
    /**
    * @}
    */
}
#endif // SOCKETCAN_H
