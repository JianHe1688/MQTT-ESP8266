#ifndef _MQTT__H
#define _MQTT__H

#include "stdint.h"

typedef enum 
{
	MQTT_PKT_CONNECT			=0x10,
	MQTT_PKT_CONNACK			=0x20,
	MQTT_PKT_PUBLISH			=0x30,
	MQTT_PKT_PUBACK				=0x40,
	MQTT_PKT_PUBREC				=0x50,
	MQTT_PKT_PUBREL				=0x62,
	MQTT_PKT_PUBCOMP			=0x70,
	MQTT_PKT_SUBSCRIBE			=0x82,
	MQTT_PKT_SUBACK				=0x90,
	MQTT_PKT_UNSUBSCRIBE		=0xA2,
	MQTT_PKT_UNSUBACK			=0xB0,
	MQTT_PKT_PINGREQ			=0xC0,
	MQTT_PKT_PINGRESP			=0xD0,
	MQTT_PKT_DISCONNECT			=0xE0
}MQTT_PacketType_e;


typedef enum
{
	QoS0=0x00,
	QoS1=0x01,
	QoS2=0x02
}MQTT_Qos_e;

typedef struct MQTT_Client_t MQTT_Client_t;

typedef void (*MQTT_Message_Handler)(MQTT_Client_t* client,const char* topic,uint16_t topic_len, uint8_t*payload, uint16_t payload_len);

typedef void (*MQTT_Event_Handler)(MQTT_Client_t* client ,uint8_t event_type);

struct MQTT_Client_t
{
	uint8_t* 	tx_buff;
	uint16_t  	tx_buff_size;
	uint16_t	tx_len;
	
	int (*hw_send_data)(uint8_t *data,uint16_t len);	

	uint8_t* 	rx_buff;
	uint16_t	rx_buff_size;
	uint16_t 	rx_len;
	int (*hw_read_data)(uint8_t *data,uint16_t len);
	
	MQTT_Message_Handler 	on_message_cb;
	MQTT_Event_Handler		on_event_cb;
	
	
	char ClientID[64];
	char UserName[64];
	char PassWord[64];
	uint16_t KeepAlive;
	
	uint8_t WillFlag;
	char WillTopic[64];
	char WillData[64];
	uint8_t WillQoS;
	uint8_t WillRetain;
	
	uint16_t MessageID;
	
};

void MQTT_Init(MQTT_Client_t* client,uint8_t* tx_buff,uint16_t tx_buff_size,uint8_t *rx_buff,uint16_t rx_buff_size );
void MQTT_Connect(MQTT_Client_t* client,uint8_t clean_session);
void MQTT_Publish(MQTT_Client_t* client, const char *topic,uint8_t*data,uint16_t data_len,MQTT_Qos_e qos,uint8_t retain);
void MQTT_Subscribe(MQTT_Client_t * client,const char*topic,uint8_t qos);
void MQTT_Unsubcribe(MQTT_Client_t* client,const char * topic);
void PingReq(MQTT_Client_t* client);
void Disconnect(MQTT_Client_t* client);
void PubAck(MQTT_Client_t* client,uint16_t MessageID);




#endif
