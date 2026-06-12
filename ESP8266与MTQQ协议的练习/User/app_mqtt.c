#include  "app_mqtt.h"
#include "string.h"
#include "stdio.h"
#include "stdlib.h"

#define	TX_BUFF_SIZE	512
#define RX_BUFF_SIZE	512
//开辟收发数组缓冲区
static uint8_t mqtt_tx_buff[TX_BUFF_SIZE];
static uint8_t mqtt_rx_buff[RX_BUFF_SIZE];
//实例化对象
static MQTT_Client_t my_client;

//驱动函数--收发函数的实现

static int Net_Send_Data(uint8_t* data,uint16_t len)
{
	//发送函数
	
	return len;
	
}

static int Net_Read_Data(uint8_t* data,uint16_t len)
{



	return 0;
}
//回调函数
static void On_MQTT_Event(MQTT_Client_t* client,uint8_t event_type)
{
	switch(event_type)
	{
		case MQTT_PKT_CONNACK:
			
			break;
		case MQTT_PKT_PUBACK:
			
			break;
		case MQTT_PKT_PINGRESP:
			
			break;
		default:
			break;
	
	}
}


static void On_MQTT_Message(MQTT_Client_t* client,const char* topic,uint16_t topic_len,uint8_t* payload,uint16_t payload_len)
{
// ==========================================================
    // 路由 1：控制 LED 灯
    // 约定的 Topic: "/device/led1/ctrl"
    // 约定的 Payload: 纯文本 "ON" 或 "OFF"
    // ==========================================================
    
    // 【最安全的 C 语言无后缀字符串匹配法】
    // 条件1：长度必须完全一致；条件2：指定长度内的字符必须完全一致
    if (topic_len == strlen("/device/led1/ctrl") && 
        strncmp(topic, "/device/led1/ctrl", topic_len) == 0)
    {
        // 走到这里，说明这封信确确实实是寄给 LED1 的！
        printf("路由成功：收到 LED1 控制指令\r\n");

        // 开始解析信纸 (Payload)
        // 同样，payload 也没有 \0，必须用 payload_len 和 strncmp 控制边界
        if (payload_len == 2 && strncmp((char*)payload, "ON", 2) == 0) 
        {
            // 操作底层硬件（比如操作 STM32 的 GPIO 寄存器）
            // GPIOA->BSRR = GPIO_BSRR_BS5; 
            printf("执行动作：LED1 已打开！\r\n");
        }
        else if (payload_len == 3 && strncmp((char*)payload, "OFF", 3) == 0) 
        {
            // GPIOA->BSRR = GPIO_BSRR_BR5;
            printf("执行动作：LED1 已关闭！\r\n");
        }
        else 
        {
            printf("错误：LED1 无法识别该指令内容: %.*s\r\n", payload_len, payload);
        }
        return; // 处理完毕，提前下班
    }
    
    // ==========================================================
    // 路由 2：控制电机速度
    // 约定的 Topic: "/device/motor/speed"
    // 约定的 Payload: 纯数字文本，比如 "1500"
    // ==========================================================
    else if (topic_len == strlen("/device/motor/speed") && 
             strncmp(topic, "/device/motor/speed", topic_len) == 0)
    {
        printf("路由成功：收到电机调速指令\r\n");
        
        // 遇到数字字符串，我们需要用 atoi() 把它转成 int 变量。
        // 但 atoi() 是遇到 '\0' 才停止的！直接传 payload 会死机！
        // 【终极解决大法】：在栈内存开一个干净的小局部数组，手动造一个标准 C 字符串。
        
        char temp_buf[16] = {0}; // 自动全部清零，自带 '\0' 结尾
        
        if (payload_len < sizeof(temp_buf)) 
        {
            // 把没有尾巴的裸数据，安全地拷贝进我们的小数组里
            memcpy(temp_buf, payload, payload_len); 
            
            // 现在 temp_buf 是一个带 '\0' 的完美字符串了！放心大胆地用标准库！
            int target_speed = atoi(temp_buf); 
            
            // 操作底层的 PWM 寄存器调速
            // TIM3->CCR1 = target_speed;
            printf("执行动作：电机速度已设置为 %d\r\n", target_speed);
        }
        return;
    }
    
    // ==========================================================
    // 默认路由：兜底处理
    // ==========================================================
    printf("? 收到未订阅的未知主题: %.*s\r\n", topic_len, topic);
}



void APP_MQTT_Init(void)
{
	//为协议底层分配内存
	MQTT_Init(&my_client,mqtt_tx_buff,TX_BUFF_SIZE,mqtt_rx_buff,RX_BUFF_SIZE);
	//挂载驱动
	my_client.hw_read_data=Net_Read_Data;
	my_client.hw_send_data=Net_Send_Data;
	//挂载回调函数
	my_client.on_event_cb=On_MQTT_Event;
	my_client.on_message_cb=On_MQTT_Message;
	//连接应用所需的配置参数--三元组
	strcpy(my_client.ClientID,"STM_Device_001");
	strcpy(my_client.UserName,"admin");
	strcpy(my_client.PassWord,"123456");
	my_client.KeepAlive=60;
	
	//发送连接报文
	MQTT_Connect(&my_client,1);

}

void MQTT_Yield(MQTT_Client_t* client) 
{
    uint8_t byte;
    
    // ==========================================================
    // 第一步：探测报头 (非阻塞读取 1 个字节)--提取固定报文的类型
    // ==========================================================
    if (client->hw_read_data(&byte, 1) <= 0) 
    {
        return; // 坑里没水，直接退出，CPU去干别的活
    }
    
    uint8_t packet_type = byte & 0xF0; 
    
    // ==========================================================
    // 第二步：破解 Base-128 变长剩余长度 (极其核心！)--提取固定报头的剩余长度
    // ==========================================================
    uint32_t multiplier = 1;//位权
    uint32_t remaining_length = 0;//数据长度
    uint8_t encoded_byte;//要处理的字节
    
    do {
        // 死等下一个字节 (在极简版协议栈中，只要有头，就默认后面的数据很快会到)
        while (client->hw_read_data(&encoded_byte, 1) == 0);//根据挂载的底层函数的函数值判断是否有值
        
        // 剥离最高位，乘上权重累加
        remaining_length += (encoded_byte & 127) * multiplier;//将第7位清零再乘于位权的值
        // 权重翻倍 (1 -> 128 -> 16384 -> ...)
        multiplier *= 128;
        
    } while ((encoded_byte & 128) != 0); // 如果最高位是 1，说明还没完，继续读！

    // ==========================================================
    // 第三步：将剩余的报文一口气全抽干，装进协议层大坑 (rx_buff)--提取后面的可变报头+有效载荷
	
    // ==========================================================
    if (remaining_length > 0) //剩余长度表示后面有数据,不是事件类型,需要提取数据来解析
    {
        // 防御性编程：如果发来的数据比我的坑还大，直接丢弃保命！
        if (remaining_length > client->rx_buff_size) return;
        
        uint32_t read_count = 0;
        // 不断抽水，直到把 remaining_length 个字节全部抽完
        while (read_count < remaining_length) //工作过程中写入的数据长度的进度个数--read_count,协议中规定的剩余长度是在前面,这就相当于告诉我们之后有多少个数据,让我们接收
        {	//挂载的读取函数(硬件接收数据到缓冲区中,并且返回接收的个数)--传入要写入的地址,以及要写入的数据长度.
            read_count += client->hw_read_data(client->rx_buff + read_count, remaining_length - read_count);
        }
    }

    // ==========================================================
    // 第四步：解析具体报文 (在 rx_buff 这个一维数组里“切蛋糕”)
    // ==========================================================
    switch(packet_type) //根据报文的类型--切分其他有效的数据
    {
        case MQTT_PKT_CONNACK:
            // CONNACK 只有 2 个字节的剩余长度，校验一下是否成功即可
            if (client->rx_buff[1] == 0x00) // 0x00 代表连接被服务器接受
            {
                if (client->on_event_cb != NULL) 
                    client->on_event_cb(client, MQTT_PKT_CONNACK); 
            }
            break;
            
        case MQTT_PKT_PUBLISH:
		{
            // 【高能预警：纯指针偏移操作】
            // 目前 rx_buff 里装的是纯净的剩余报文：[Topic长度高字节, Topic长度低字节, Topic字符串..., Payload...]
            
            // 1. 提取 Topic 长度 (大端模式合并两个字节)
            uint16_t topic_len = ( (uint16_t)client->rx_buff[0] << 8) | (uint16_t)client->rx_buff[1];
            
            // 2. 定位 Topic 字符串的起始地址
            // &client->rx_buff[2] 代表跳过前两个长度字节
            char* topic_ptr = (char*)&client->rx_buff[2];
            
            // 3. 定位 Payload (真实数据) 的起始地址
            // Payload 的位置 = 2 (长度占用) + 主题的实际长度
            uint8_t* payload_ptr = &client->rx_buff[2 + topic_len];
            
            // 4. 计算 Payload 的长度
            // 总长度减去 Topic 相关的开销，剩下的全是 Payload
            uint16_t payload_len = remaining_length - 2 - topic_len;
            
            // 5. 扣动扳机！把切好的蛋糕块，通过指针首地址交出去
            if (client->on_message_cb != NULL) 
            {

                client->on_message_cb(client, (char*)topic_ptr,topic_len, payload_ptr, payload_len);
            }
            break;
		}
        case MQTT_PKT_PINGRESP:
            if (client->on_event_cb != NULL) 
                client->on_event_cb(client, MQTT_PKT_PINGRESP); 
            break;
            
        default:
            break;
    
	}

}





void App_MQTT_Task(void)
{
	MQTT_Yield(&my_client);
}
