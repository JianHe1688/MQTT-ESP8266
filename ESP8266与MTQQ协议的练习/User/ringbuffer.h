#ifndef _RINGBUFFER__H
#define _RINGBUFFER__H

#include "stdio.h"
#include "stdint.h"
#define	RING_BUFF_SIZE		512

typedef struct
{
	uint8_t 	buffer[RING_BUFF_SIZE];
	uint16_t	head;
	uint16_t	tail;
}RingBuffer_t;

void RingBuffer_Init(RingBuffer_t* rb);

int RingBuffer_Write(RingBuffer_t* rb,uint8_t data);

int RingBuffer_Read(RingBuffer_t* rb,uint8_t* data,uint16_t len);

#endif
