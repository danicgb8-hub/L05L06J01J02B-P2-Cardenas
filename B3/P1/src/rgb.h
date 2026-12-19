#ifndef __RGB_H
#define __RGB_H
  
  #include "stm32f4xx_hal.h"
  
  int Init_Th_RGB (void);
  int Init_Th_test_RGB (void);
  
  typedef enum{
    Pin_R = GPIO_PIN_13,
    Pin_G = GPIO_PIN_12,
    Pin_B = GPIO_PIN_11
  }RGB_Pin;
  
  typedef enum{
    Duracion_R = 1000,     // 1000ms = 1s
    Duracion_G = 500,      // 500 ms
    Duracion_B = 300       // 300ms
  }RGB_Duracion;
  
  typedef enum{
    Encender = 0x01,
    Apagar = 0x02,
    Parpadear = 0x03
  }RGB_Accion;
  
  typedef struct{
    RGB_Pin pin;
    RGB_Accion accion;
    RGB_Duracion duracion;      //Expresada en ticks de 1ms
  }MSG_RGB;
  
#endif