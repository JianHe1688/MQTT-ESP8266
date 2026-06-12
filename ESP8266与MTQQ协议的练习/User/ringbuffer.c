#include "ringbuffer.h"
#include "string.h"

void RingBuffer_Init(RingBuffer_t* rb)
{
	//校验参数
	if(rb==NULL)	return;
	//对指针清空防止野指针
	rb->head=0;
	rb->tail=0;
	//对缓冲区清0
	memset(rb->buffer,0,sizeof(rb->buffer));
}
int RingBuffer_Write(RingBuffer_t* rb ,uint8_t data)
{
	if(rb==NULL)	return	0;
	
	uint16_t next_head=(rb->head+1)%RING_BUFF_SIZE;
	
	if(next_head==rb->tail)
	{
		return 0;//缓冲区满了
	}

	rb->buffer[rb->head]=data;
	
	rb->head=next_head;
	
	return	1;
}
int RingBuffer_Read(RingBuffer_t* rb,uint8_t* data,uint16_t len)
{
	if(rb==NULL || data==NULL)
	{
		return 0;
	}
	uint16_t read_count=0;
	while((read_count<len )&&(rb->head !=rb->tail))
	{
		data[read_count]=rb->tail;
		rb->tail=(rb->tail+1)%RING_BUFF_SIZE;
		read_count++;
	}
	
	return read_count;
}
uint16_t RingBuffer_Getcount(RingBuffer_t *rb)
{
	if(rb==NULL)	return 0;
	
	if(rb->head>=rb->tail)
	{
		return	rb->head-rb->tail;
	}

	else
	{
		return (RING_BUFF_SIZE-rb->tail)+rb->head;
	}

}
