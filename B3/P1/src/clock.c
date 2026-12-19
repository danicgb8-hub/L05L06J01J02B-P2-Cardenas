#include "cmsis_os2.h"                          // CMSIS RTOS header file
 
osThreadId_t tid_clock;                        // thread id
 
void Th_clock (void *argument);                   // thread function

//Timer periodico de 1s
osTimerId_t tim_clock_id;

//Variables para gestión del reloj
int8_t segundos;
int8_t minutos;
int8_t horas;

//CallBack del timer
void TimerClock_CallBack(void *arg);
 
int Init_Th_Clock (void) {
  
  //Inicializamos variables
  segundos = 0;
  minutos = 0;
  horas = 0;
  
  tim_clock_id = osTimerNew(TimerClock_CallBack, osTimerPeriodic,NULL, NULL);
  
  const osThreadAttr_t attr_clk = {.name = "Th_clok"};
  tid_clock = osThreadNew(Th_clock, NULL, &attr_clk);
  if (tid_clock == NULL) {
    return(-1);
  }
 
  return(0);
}
 
void Th_clock (void *argument) {
  
  osTimerStart(tim_clock_id, 1000);
  
  while (1) {
    
    //Estructura básica del reloj
//    osDelay(1000);
//    if(segundos < 59){
//      segundos++;
//    } else if (minutos < 59) {
//      segundos = 0;
//      minutos++;
//    } else if(horas < 23){
//      segundos = 0;
//      minutos = 0;
//      horas++;
//    } else {
//      segundos = 0;
//      minutos = 0;
//      horas = 0;
    
    osThreadFlagsWait(0x01, osFlagsWaitAll, osWaitForever);
    if(segundos < 59){
      segundos++;
    } else if (minutos < 59) {
      segundos = 0;
      minutos++;
    } else if(horas < 23){
      segundos = 0;
      minutos = 0;
      horas++;
    } else {
      segundos = 0;
      minutos = 0;
      horas = 0;
    }
    
  }
}


void TimerClock_CallBack(void *arg){
  osThreadFlagsSet(tid_clock, 0x01);
}
