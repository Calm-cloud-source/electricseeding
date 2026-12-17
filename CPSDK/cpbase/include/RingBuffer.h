/**
* @file ringbuffer.h
* @brief 一些常用数据结构体的定义
* @details  \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/5/30
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef _NO_LOCK_QUEUE_H_
#define _NO_LOCK_QUEUE_H_

namespace cpdevice {
	class RingBufferImpl;
	class RingBuffer {
	public:
		RingBuffer(unsigned int size);

		~RingBuffer();

		unsigned int get(unsigned char *buffer, unsigned int len);

		unsigned int put(const unsigned char *buffer, unsigned int len);

		unsigned int used() const;

		unsigned int getsize() const;

		unsigned int unused();

		static unsigned long roundup_power_of_two(unsigned long val);

	private:
		inline bool is_power_of_2(unsigned long n) {
			return (n != 0 && ((n & (n - 1)) == 0));
		};


	private:
		RingBufferImpl* mImpl;
	};
}
 
#endif
 
