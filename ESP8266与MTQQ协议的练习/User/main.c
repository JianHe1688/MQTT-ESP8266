#include "stm32f10x.h"                  // Device header
#include "stdio.h"
#include "app_mqtt.h"

int main(void)
{

	APP_MQTT_Init();
	while (1)
	{
		App_MQTT_Task();
	}
}
