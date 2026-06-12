#include "mqtt.h"
#include "stdio.h"
#include "string.h"

//二级指针+工具函数
//写入单字节
static void Write_Uint8(uint8_t * *p,uint8_t value)
{
		**p=value;
		p++;
}
//二级指针+工具函数
//写入两个字节	
static void Write_Uint16(uint8_t **p, uint16_t value)
{
	*(*p)++=(value>>8)&0xff;
	*(*p)++=value&0xff;
}

//写入多字节
static void Write_Byte(uint8_t ** p,const uint8_t* data ,uint16_t len)
{
	memcpy(*p,data,len);
	*p+=len;
	
}
//写入字符串--2个字节的长度(MSB,LSB大端序)+数据
static void Write_String(uint8_t **p, const char* str)
{
		uint16_t len=strlen(str);
		Write_Uint16(p,len);//写入的len是数字的大小
		Write_Byte(p,(const uint8_t*)str,len);//len:数据的个数
}
/*
 * @brief  处理 MQTT 极其变态的“变长剩余长度 (Base-128)”编码
 * @logic  如果长度大于 127，单字节存不下，就把最高位 (0x80) 置为 1 作为进位标志，
 * 剩下的 7 位存实际数据，直到算完为止。
 */
static void Encode_Remaining_Length(uint8_t **p,uint16_t len)
{
	do{
		uint8_t Byte=len%128;//获取低7位
		len/=128;//为下一个位准备
		if(len>0)
		{
			//高位置1作为标志位
			Byte |=0x80;
		}
		Write_Uint8(p,Byte);
	}while(len>0);
}


/*
初始化内存空间

*/
void MQTT_Init(MQTT_Client_t* client,uint8_t* tx_buff,uint16_t tx_buff_size,uint8_t *rx_buff,uint16_t rx_buff_size )
{
	memset(client,0,sizeof(MQTT_Client_t));
	
	client->tx_buff=tx_buff;
	client->tx_buff_size=tx_buff_size;
	
	client->rx_buff=rx_buff;
	client->rx_buff_size=rx_buff_size;
	
	client->MessageID=1;	
}

/*
连接服务器--发送的第一个报文

*/
void MQTT_Connect(MQTT_Client_t* client,uint8_t clean_session)
{
	//有效载荷长度
	uint16_t payload_len=2+strlen(client->ClientID);
	if(client->WillFlag)
	{
		payload_len=2+strlen(client->WillData)+2+strlen(client->WillTopic);
	}
	
	if(strlen(client->UserName))
	{
		payload_len=2+strlen(client->UserName);
	}
	
	if(strlen(client->PassWord))
	{
	
		payload_len=2+strlen(client->PassWord);
	}
	//剩余长度
	uint16_t remaining_len=10+payload_len;
	
	//创建一级指针
	uint8_t * cursor=client->tx_buff;//为什么不能直接tx_buff
	
	//写入固定报头
	//协议类型
	Write_Uint8(&cursor,MQTT_PKT_CONNECT);
	//剩余长度
	Encode_Remaining_Length(&cursor,remaining_len);
	
	//写入可变报头
	//协议名
	Write_String(&cursor,"MQTT");//给出字符串自动填写字符串的长度以及写入数据
	//协议版本
	Write_Uint8(&cursor,0x04);
	
	//引入临时变量拼接连接标志
	uint8_t	flag=0;
	if(clean_session)
	{
		flag |=(0x01<<1);
		
	}
	if(client->WillFlag)
	{
		flag |=(0x01<<2);
		flag |=(client->WillQoS<<3);
		if(client->WillRetain)
		{
			flag |=(0x01<<5);
		}
	}
	if(strlen(client->PassWord))
	{
		flag |= (0x01<<6);
	}
	if(strlen(client->UserName))
	{
		flag |=(0x01<<7);
	}
	//写入连接标志
	Write_Uint8(&cursor,flag);

	//写入保持连接时间
	Write_Uint16(&cursor,client->KeepAlive);
	
	//有效载荷
	//客户端标识
	Write_String(&cursor,client->ClientID);
	//遗嘱主题
	if(client->WillFlag)
	{
		Write_String(&cursor,client->WillTopic);
		Write_String(&cursor,client->WillData);
	}
	if(strlen(client->UserName))
	{
		Write_String(&cursor,client->UserName);
	}
		
	if(strlen(client->PassWord))
	{
	
		Write_String(&cursor,client->PassWord);
	}
	//发送数据
	//计算大小
	
	client->tx_len=cursor-client->tx_buff;
	//如果存在发送函数就发送数据
	if(client->hw_send_data)
	{
		client->hw_send_data(client->tx_buff,client->tx_len);
	}
}





/*
发布消息
*/
void MQTT_Publish(MQTT_Client_t* client, const char *topic,uint8_t*data,uint16_t data_len,MQTT_Qos_e qos,uint8_t retain)
{
	//计算剩余长度
	//主题长度
	uint16_t topic_len=strlen(topic);
	//主题长度+有效载荷(数据)
	uint16_t remain_len=2+topic_len+data_len;
	//标识符
	if(qos>QoS0)
	{
		remain_len+=2;
	}
	
	//创建一级指针
	uint8_t* cursor=client->tx_buff;
	//写入固定报头
	Write_Uint8(&cursor,MQTT_PKT_PUBLISH | (0x01<<3) |(qos<<1) |(retain));
	//写入剩余长度
	Encode_Remaining_Length(&cursor,remain_len);
	
	//可变报头
	//主题
	Write_String(&cursor,topic);
	//标识符
	if(qos>QoS0)
	{//自增
		Write_Uint16(&cursor,client->MessageID++);
		//防止溢出
		if(client->MessageID==0)	client->MessageID=1;
	}
	
	//有效载荷--复制进去
	Write_Byte(&cursor,data,data_len);
	
	//计算报文长度
	client->tx_len=cursor-client->tx_buff;
	
	//发送报文
	if(client->hw_send_data)	client->hw_send_data(client->tx_buff,client->tx_len);
	
}


/*
订阅主题
*/
void MQTT_Subscribe(MQTT_Client_t * client,const char*topic,uint8_t qos)
{
	//计算剩余长度
	uint32_t remain_len=2+2+strlen(topic)+1;
	
	//创建一级指针
	uint8_t * cursor=client->tx_buff;
	
	//写入固定报头
	Write_Uint8(&cursor,MQTT_PKT_SUBSCRIBE);
	//写入剩余长度
	Write_Uint8(&cursor,remain_len);
	//写入跟踪状态的标识符--需自增和防止溢出
	Write_Uint8(&cursor,client->MessageID++);
	if(client->MessageID==0)	client->MessageID=1;
	//写入topic主题
	Write_String(&cursor,topic);
	//写入QoS服务等级质量
	Write_Uint8(&cursor,qos);
	
	//计算报文长度
	client->tx_len=cursor-client->tx_buff;
	
	if(client->hw_send_data)	client->hw_send_data(client->tx_buff,client->tx_len);
	
}


/*
	取消订阅
*/
void MQTT_Unsubcribe(MQTT_Client_t* client,const char * topic)
{
	//计算剩余长度
	uint16_t remaining_len=2+2+strlen(topic);
	//创建一级指针
	uint8_t* cursor=client->tx_buff;
	//固定报头
	Write_Uint8(&cursor,MQTT_PKT_UNSUBSCRIBE);
	//写入剩余长度
	Encode_Remaining_Length(&cursor,remaining_len);
	//写入报文标识符--自增且防止溢出
	Write_Uint16(&cursor,client->MessageID++);
	if(client->MessageID==0)	client->MessageID=1;
	//写入topic主题
	Write_String(&cursor,topic);
	//计算报文长度
	client->tx_len=cursor-client->tx_buff;
	if(client->hw_send_data)	client->hw_send_data(client->tx_buff,client->tx_len);
}


/*
发起心跳
*/
void PingReq(MQTT_Client_t* client)
{
	//只有固定报头
	//创建一级指针
	uint8_t *cursor=client->tx_buff;
	
	//写入固定报头
	Write_Uint8(&cursor,MQTT_PKT_PINGREQ);
	//写入剩余长度0
	Write_Uint8(&cursor,0x00);
	client->tx_len=cursor- client->tx_buff;
	if(client->hw_send_data)	client->hw_send_data(client->tx_buff,client->tx_len);

}

/*
主动断开连接

*/
void Disconnect(MQTT_Client_t* client)
{
	//只有固定报头
	//剩余长度=0
	//创建一级指针
	uint8_t *cursor=client->tx_buff;
	
	Write_Uint8(&cursor,MQTT_PKT_DISCONNECT);
	//写入剩余长度
	Write_Uint8(&cursor,0x00);
	//计算报文长度
	client->tx_len=cursor-client->tx_buff;
	if(client->hw_send_data)	client->hw_send_data(client->tx_buff,client->tx_len);
	
}

/*
回复ACK报文

*/
void PubAck(MQTT_Client_t* client,uint16_t MessageID)
{
	

	uint8_t *cursor=client->tx_buff;
	//写入固定报头
	Write_Uint8(&cursor,MQTT_PKT_PUBACK);
	//写入剩余长度--2
	Write_Uint8(&cursor,0x02);
	//写入可变报头--对方的报文标识符
	Write_Uint16(&cursor,MessageID);
	//计算报文长度
	client->tx_len=cursor-client->tx_buff;
	if(client->hw_send_data)	client->hw_send_data(client->tx_buff,client->tx_len);
}
