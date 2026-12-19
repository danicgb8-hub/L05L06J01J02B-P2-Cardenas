#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "rgb.h"
 
osThreadId_t tid_Th_RGB;
osThreadId_t tid_Th_RGB_test;
void Th_RGB (void *argument);
void Th_RGB_test(void *argument);


/*Variables y funciones timer virtual*/
osTimerId_t timer_rgb;
void TimerParpadeo_CallBack(void *arg);

/*-----------------------------------------
  LEDS RGB ACTIVOS A NIVEL BAJO (RESET)
------------------------------------------- */

/*-------------------------------------------
MODO PARPADEO:
    - RED: 1s = 1000ms
    - GREEN: 500ms
    - BLUE: 300ms
--------------------------------------------*/

/*-----INICIALIZACION DE PINES RGB------*/
/*Variables*/
GPIO_InitTypeDef gpio_rgb;

/*Funciones*/
void GPIO_Init_RGB(GPIO_InitTypeDef *gpio);
void Accion_RGB( MSG_RGB msg );
void Reset_RGB(void);


/*--------COLA DE COMUNICACION---------*/
osMessageQueueId_t id_queue_RGB;

// Mensaje que recibo
MSG_RGB msg_recibido;

 
int Init_Th_RGB (void) {
  
  GPIO_Init_RGB(&gpio_rgb);
  
  timer_rgb = osTimerNew(TimerParpadeo_CallBack, osTimerPeriodic, NULL, NULL);
  
  id_queue_RGB = osMessageQueueNew(6, sizeof(MSG_RGB), NULL);
  
  const osThreadAttr_t attr = { .name = "RGB" };
  
  tid_Th_RGB = osThreadNew(Th_RGB, NULL, &attr);
  if (tid_Th_RGB == NULL) {
    return(-1);
  }
 
  return(0);
}

int Init_Th_test_RGB (void){
  
  tid_Th_RGB_test = osThreadNew(Th_RGB_test, NULL, NULL);
  if (tid_Th_RGB_test == NULL) {
    return(-1);
  }
 
  return(0);
}
 
void Th_RGB (void *argument) {
  
  while (1) {
    osMessageQueueGet(id_queue_RGB, &msg_recibido, NULL, osWaitForever);
    Reset_RGB();
    Accion_RGB(msg_recibido);
  }
}

void Th_RGB_test(void *argument){
  
    MSG_RGB msg_enviado = {.accion = Parpadear, .pin =Pin_B, .duracion = Duracion_B};
    osDelay(100);
    osMessageQueuePut(id_queue_RGB, &msg_enviado, NULL, osWaitForever);
    osDelay(5000);
    
//    msg_enviado.accion = Apagar;
//    osMessageQueuePut(id_queue_RGB, &msg_enviado, NULL, osWaitForever);

    
  while(1){
    
//    osMessageQueuePut(id_queue_RGB, &msg_enviado, NULL, osWaitForever);
//    osDelay(5000);
    
//    msg_enviado.accion = Apagar;
//    osMessageQueuePut(id_queue_RGB, &msg_enviado, NULL, osWaitForever);
//    osDelay(1000);
//    
//    msg_enviado = (MSG_RGB){.accion = Parpadear, .pin = Pin_B, .duracion = Duracion_B};
//    osMessageQueuePut(id_queue_RGB, &msg_enviado, NULL, osWaitForever);
//    osDelay(2000);
//    
//    msg_enviado = (MSG_RGB){.pin = Pin_G, .duracion = Duracion_G};
//    osMessageQueuePut(id_queue_RGB, &msg_enviado, NULL, osWaitForever);
//    osDelay(2000);
  }
}



/*-----------------------------
    INICIALIZA PINES DEL RGB
-------------------------------*/
void GPIO_Init_RGB(GPIO_InitTypeDef *gpio){
  
  __HAL_RCC_GPIOD_CLK_ENABLE();
  
  gpio->Mode = GPIO_MODE_OUTPUT_PP;
  gpio->Speed = GPIO_SPEED_FREQ_HIGH;
  gpio->Pull = GPIO_NOPULL;
  
  /*  CONFIGURACION LED RED  */
  gpio->Pin = GPIO_PIN_13;
  HAL_GPIO_Init(GPIOD, gpio);
  HAL_GPIO_WritePin(GPIOD, gpio->Pin, GPIO_PIN_SET);
  /*  CONFIGURACION LED GREEN  */
  gpio->Pin = GPIO_PIN_12;
  HAL_GPIO_Init(GPIOD, gpio);
  HAL_GPIO_WritePin(GPIOD, gpio->Pin, GPIO_PIN_SET);
  /*  CONFIGURACION LED BLUE  */
  gpio->Pin = GPIO_PIN_11;
  HAL_GPIO_Init(GPIOD, gpio);
  HAL_GPIO_WritePin(GPIOD, gpio->Pin, GPIO_PIN_SET);
}


/*---------------------------------------
  ANALIZA E IMPLEMENTA INFO EN MENSAJE
-----------------------------------------*/
void Accion_RGB( MSG_RGB msg ){
  
  switch(msg.accion){
  
    case Encender:
      HAL_GPIO_WritePin(GPIOD, msg.pin, GPIO_PIN_RESET);    // Activo a nivel bajo
    break;
    
    case Apagar:
      HAL_GPIO_WritePin(GPIOD, msg.pin, GPIO_PIN_SET);      // Desactivo a nivel alto
    break;
  
    
    case Parpadear:
      osTimerStart(timer_rgb, msg_recibido.duracion);
    break;
  
  }
}


/*--------------------------------------------------
  RESETEA RGB PARA QUE NO SE SUPERPONGAN COLORES
---------------------------------------------------*/
void Reset_RGB(void){
  
  // Apago el timer si esta encendido
  if(osTimerIsRunning(timer_rgb) == 1 ){
    osTimerStop(timer_rgb);
  }
  
  // Apago todos los leds
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_13, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_11, GPIO_PIN_SET);
  
}

void TimerParpadeo_CallBack(void *arg){
  HAL_GPIO_TogglePin(GPIOD, msg_recibido.pin);
}

