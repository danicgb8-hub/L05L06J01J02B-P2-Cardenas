#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "com.h"
#include "Driver_USART.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define FLAG_TX_OK 0X01U
 
osThreadId_t tid_Th_Com;
osThreadId_t tid_Th_Com_test;
void Th_Com (void *argument);
void Th_Com_test(void *argument);

/*Driver para configurar la USART*/
extern ARM_DRIVER_USART Driver_USART3;
static ARM_DRIVER_USART *USART_drv = &Driver_USART3;

/*  FUNCIONES USART  */
void Usart_Init(void);
void USART_Callback(uint32_t event);



/*--------COLA DE COMUNICACION---------*/
osMessageQueueId_t id_queue_Com;

MSG_Com msg_recibido_com;
 
int Init_Th_Com (void) {
  
  id_queue_Com = osMessageQueueNew(10, sizeof(MSG_Com), NULL);
  
  const osThreadAttr_t attr = { .name = "COM-PC" };
  tid_Th_Com = osThreadNew(Th_Com, NULL, &attr);
  if (tid_Th_Com == NULL) {
    return(-1);
  }
 
  return(0);
}
 

int Init_Th_Com_test (void){
  
  tid_Th_Com_test = osThreadNew(Th_Com_test, NULL, NULL);
  if (tid_Th_Com_test == NULL) {
    return(-1);
  }
 
  return(0);
}


void Th_Com (void *argument) {
  
  Usart_Init();
  
  while (1) {
    
    osMessageQueueGet(id_queue_Com, &msg_recibido_com, NULL, osWaitForever);
    if (USART_drv->Send(msg_recibido_com.mensaje_Com, strlen(msg_recibido_com.mensaje_Com)) == ARM_DRIVER_OK){
      osThreadFlagsWait(FLAG_TX_OK, osFlagsWaitAny, osWaitForever);
    }
    //Delay para que no saque tantos mensajes por pantalla
    osDelay(300);
    
  }
}

void Th_Com_test(void *argument){
  
  MSG_Com msg_enviado_com = {.mensaje_Com = "Hola\n\r"};
  
  while(1){
    
    osMessageQueuePut(id_queue_Com, &msg_enviado_com, NULL, osWaitForever);
    osDelay(2000);
    
  }
}


/*-----------------
    FUNCIONES       
-------------------*/

void Usart_Init(void){
  
  USART_drv->Initialize(USART_Callback);      //Inicializa registrando el callback
  
  USART_drv->PowerControl(ARM_POWER_FULL);    //Enciende el periférico
  
  // Congiguracion: Asíncrono, manda/recive 8 bits, sin bit de paridas, 1 bit de stop, sin control de flujo 
  // y 115200 Baudios
  USART_drv->Control(ARM_USART_MODE_ASYNCHRONOUS | ARM_USART_DATA_BITS_8 | 
                     ARM_USART_PARITY_NONE | ARM_USART_STOP_BITS_1 | 
                     ARM_USART_FLOW_CONTROL_NONE,  115200);
  
  USART_drv->Control(ARM_USART_CONTROL_TX, 1);
  USART_drv->Control(ARM_USART_CONTROL_RX, 1);
}

void USART_Callback(uint32_t event){
  if( event & ARM_USART_EVENT_SEND_COMPLETE){
    osThreadFlagsSet(tid_Th_Com, FLAG_TX_OK);
  }
}