#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "principal.h"
 
osThreadId_t tid_Th_Principal;                        // thread id
void Th_Principal (void *argument);                   // thread function


/*    VISTA MEDIDA TEMPORAL    

- Pulsacion Corta de Centro: Empieza/Para medicion
- Pulsacion Larga de Centro: Cambia de MODO
- Arriba/Abajo pone Imax/Imin y Vmax/Vmin a 0
- Derecha/Izquierda cambia de vista, medicion se queda activa hasta que se pare
*/

/*    VISTA CONFIGURACION ALE (dentro de modo medir)
- Pulsacion Corta de Centro: Confirma cambio en Imax
- Pulsacion Larga de Centro: Cambia de modo
- Arriba/Abajo: Para configurar Imax
- Dercha/Izquierda: Cambia de vista dentro de modo Medir

-> Independientemente del MODO si se supera la Imax, se producira un pitido de 2s y se cambiara de vista
   de esta vista solo se sale cuando se deje de superar Imax
   
-> Flags 0x08U avisa de que se ha sobrepasado Imax
*/


/*
UMBRAL DE CORRIENTE

- Pin ALE es activo a nivel bajo, por defecto esta a 3.3V, por ello necesitamos GPIO pull up
- Queremos hacer que se active cuando se supere cierta corriente, relacionada con el voltaje (VBus)  mediante Rshunt
*/


/*    VARIABLES PROPIAS DEL HILO PRINCIPAL    */

Situacion situacion;  //Inicialización por defecto en REPOSO
Situacion situacion_guardada;
uint8_t rgb_enviado;  //Indica si se ha enviado ya lo que tiene que hacer el RGB

/*------Variables para medida temporal-----*/
uint8_t medida_temporal_activa;     //1 -> Se esta midiendo, 0 -> No se mide nada
double voltaje_medio;
double corriente_media;
double medidas_realizadas;
double potencia_media;

/*-------->Variables para configuracion de ALE*/
double Imax_querida;             //Para elegir que Imax queremos
double Imax_actualizada;


/*--------------------------------------------------
              COLAS PARA LA COMUNICACION            
---------------------------------------------------*/

/*---------I2C--------*/
extern osMessageQueueId_t id_queue_I2C_entrada;
extern osMessageQueueId_t id_queue_I2C_salida;
extern osMessageQueueId_t id_queue_I2C_Ale;
/*------JoyStick-----*/
extern osMessageQueueId_t id_queue_ThJoy;
/*--------RGB-------*/
extern osMessageQueueId_t id_queue_RGB;
/*--------LCD-------*/
extern osMessageQueueId_t id_queue_LCD;
/*--------PWM-------*/
extern osMessageQueueId_t id_queue_PWM;
/*------COM_PC------*/
extern osMessageQueueId_t id_queue_Com;

/*-----------------------------------------
        VARIABLES PARA CADA MODULO
-------------------------------------------*/
/*---------I2C--------*/
I2C_Operacion medir;
double Voltaje, Vmax, Vmin, Corriente, Imax, Imin, Potencia, Temperatura;
/*------JoyStick-----*/
MSG_Joy puls_Joy;       // -> 0, pulsacion corta; 1, pulsacion larga
/*--------RGB-------*/
MSG_RGB configuracion_rgb;
/*------Clock-------*/
extern int8_t  segundos;
extern int8_t minutos;
extern int8_t horas;
extern osTimerId_t tim_clock_id;
int8_t config_s, config_min, config_h;
MSGQUEUE_LCD_t mensaje_A_LCD;
/*--------PWM-------*/
uint8_t beep;               // -> PulsacionLarga (1), Grave; PulsacionCorta (0), Agudo
/*------COM_PC------*/
MSG_Com msg_Com;

int Init_Th_Principal (void) {
 
  
  const osThreadAttr_t attr = { .name = "Principal" };
  tid_Th_Principal = osThreadNew(Th_Principal, NULL, &attr);
  
  if (tid_Th_Principal == NULL) {
    return(-1);
  }
 
  return(0);
}
 
void Th_Principal (void *argument) {
  
  // CONFIGURACION DE MODO REPOSO (POR DEFECTO AL ARRANCAR)
  situacion = (Situacion){.estado = Reposo, .estado_medir = Modo_1, .estado_configuracion = Config_Horas};
  /*RGB*/
  configuracion_rgb = (MSG_RGB){.pin = Pin_R, .accion = Parpadear, .duracion = Duracion_R};
  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
  /*I2C*/
  medir = I2C_INA_Power_Down;
  osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
  /*Medida temporal*/
  voltaje_medio = 0;
  corriente_media = 0;
  potencia_media = 0;
  medidas_realizadas = 1;
  
  Imax_querida = 1.5;
  
  
  while (1) {
    switch(situacion.estado){
      
      /*-------------------------------------------
                      MODO REPOSO                 
      ---------------------------------------------*/
      case Reposo:
      /*  GESTIÓN JOYSTICK  */
      if (osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) ==  osOK){//Esperamos 100ms para no bloquear
            if(puls_Joy.tipo_pulsacion == 1){                                   //Pulsacion Larga
              beep = 1;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, 0U);
              if( puls_Joy.pin_joy == Centro){                                  //Centro 
                  situacion.estado = Medir;
                  rgb_enviado = 0;
                  configuracion_rgb = (MSG_RGB){.pin = Pin_G, .duracion = Duracion_G, .accion = Parpadear};
                  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                  medir = I2C_INA_WakeUp;
                  osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);   //Despertamos al INA
              }
            } else if (puls_Joy.tipo_pulsacion == 0){                             //Pulsacion corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, 0U);
            }
        }
      /*  Temperatura  */
      medir = I2C_Read_LM75B_Temperatura;
      osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
      osMessageQueueGet(id_queue_I2C_salida, &Temperatura, NULL, 200);
      
      /*  LCD PRIMERA LINEA  */
      mensaje_A_LCD.linea = 1;
      snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "SBM 2026   T %.1f C", Temperatura);
      osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
      
      /*  LCD SEGUNDA LINEA  */
      mensaje_A_LCD.linea = 2;
      snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD), "%02d:%02d:%02d",horas,minutos,segundos);
      osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
        
        /*-----------------------------------------------------------------
        En este modo ALE nunca saltara porque el INA está en power down
        -------------------------------------------------------------------*/
        
      /*Gestion de ALE si ocurre una interrpcion*/
       if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
          //Enviamos pitido especial por sobrepasar Imax
          beep = 2;
          osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
          //Enviamos mensaje a Teraterm
          snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
          osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
          //Pasamoa a estado de alerta
          situacion_guardada = situacion;
          situacion.estado = Medir;
          situacion.estado_medir = Alerta;
        }
      
      //osDelay(200);   // Esperamo 200ms + 100ms del Joystick para dejar mensajes un tiempo en LCD
      break;
      
      /*-----------------------------------------------------
                            MODO MEDIR                      
      ------------------------------------------------------*/
      case Medir:
        switch(situacion.estado_medir){
          
          /*--------------------------------------
                      MEDIR MODO 1                
          ----------------------------------------*/
          case Modo_1:    // MUESTRA LA CORRIENTE Y LA TENSION (JUNTO A HORA Y T)
          
          /*  GESTIÓN JOYSTICK  */
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){  //Ha habido pulsacion
            if(puls_Joy.tipo_pulsacion == 0){   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Derecha){                        //Derecha
                situacion.estado_medir = Modo_2;
              } else if (puls_Joy.pin_joy == Izquierda){              //Izquierda
                  situacion.estado_medir = Modo_Ale;
              } else if (puls_Joy.pin_joy == Arriba){                 //Arriba
                  Imax = 0;
                  Imin = 0;
              } else if (puls_Joy.pin_joy == Abajo){                  //Abajo
                  Vmax = 0;
                  Vmin = 0;
              }
            } else if (puls_Joy.tipo_pulsacion == 1){ //Pulsacion Larga
                beep = 1;
                osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
                if(puls_Joy.pin_joy == Centro){                       //Centro
                  config_s = 0; config_min = 0; config_h = 0;         //Ponemos variables de configuracion a 0
                  situacion.estado = Configuracion;
                  situacion.estado_medir = Modo_1;
                  /*RGB*/
                  configuracion_rgb = (MSG_RGB){.pin = Pin_B, .duracion = Duracion_B, .accion = Parpadear};
                  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                }
              }
          }
          // Temperatura
          medir = I2C_Read_LM75B_Temperatura;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Temperatura, NULL, osWaitForever);
          // Corriente
          medir = I2C_Read_INA_Corriente;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Corriente, NULL, osWaitForever);
          Imax = (Corriente > Imax) ? Corriente : Imax;
          Imin = (Corriente < Imin) ? Corriente : Imin;
          // Voltage
          medir = I2C_Read_INA_Voltage_Bus;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Voltaje, NULL, osWaitForever);
          Vmax = (Voltaje > Vmax) ? Voltaje : Vmax;
          Vmin = (Voltaje < Vmin) ? Voltaje : Vmin;
          
          /*  LCD PRIMERA LINEA  */
          mensaje_A_LCD.linea = 1;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "%02d:%02d:%02d     T %.1f C",horas,minutos,segundos,Temperatura);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "I: %.2f mA   V: %.2f V",Corriente, Voltaje);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  COM-PC  */
          snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "%02d:%02d:%02d-->I: %.2f mA  V: %.2f V\n\r", horas,minutos,segundos,Corriente,Voltaje);
          osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
         if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
            //Enviamos pitido especial por sobrepasar Imax
            beep = 2;
            osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
            //Enviamos mensaje a Teraterm
            snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
            osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
            //Pasamoa a estado de alerta
            situacion_guardada = situacion;
            situacion.estado = Medir;
            situacion.estado_medir = Alerta;
          }
          break;
          
          
          /*-------------------------------------------------
                            MEDIR MODO 2                     
          ---------------------------------------------------*/
          case Modo_2:    // MUESTRA IMAX E IMIN
          /*  GESTIÓN JOYSTICK  */
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){  //Ha habido pulsacion
            if(puls_Joy.tipo_pulsacion == 0){   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Derecha){                            //Derecha
                situacion.estado_medir = Modo_3;
              } else if (puls_Joy.pin_joy == Izquierda){                  //Izquierda
                  situacion.estado_medir = Modo_1;
              } else if (puls_Joy.pin_joy == Arriba){                     //Arriba
                  Imax = 0;
                  Imin = 0;
              } else if (puls_Joy.pin_joy == Abajo){                      //Abajo
                  Vmax = 0;
                  Vmin = 0;
              }
            } else if (puls_Joy.tipo_pulsacion == 1){ //Pulsacion Larga
                beep = 1;
                osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
                if(puls_Joy.pin_joy == Centro){                           //Centro
                  config_s = 0; config_min = 0; config_h = 0;             //Ponemos variables de configuracion a 0
                  situacion.estado = Configuracion;
                  situacion.estado_medir = Modo_1;
                  /*RGB*/
                  configuracion_rgb = (MSG_RGB){.pin = Pin_B, .duracion = Duracion_B, .accion = Parpadear};
                  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                }
              }
          }
          // Temperatura
          medir = I2C_Read_LM75B_Temperatura;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Temperatura, NULL, osWaitForever);
          
          /*  Medicion de corriente  */
          medir = I2C_Read_INA_Corriente;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Corriente, NULL, osWaitForever);
          Imax = (Corriente > Imax) ? Corriente : Imax;
          Imin = (Corriente < Imin) ? Corriente : Imin;
          
          /*  LCD PRIMERA LINEA  */
          mensaje_A_LCD.linea = 1;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "%02d:%02d:%02d     T %.1f C",horas,minutos,segundos,Temperatura);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "Imax:%.2fmA Imin:%.2fmA",Imax, Imin);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  COM-PC  */
          snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "%02d:%02d:%02d-->Imax:%.2fmA Imin:%.2fmA\n\r", horas,minutos,segundos,Imax, Imin);
          osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
         if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
            //Enviamos pitido especial por sobrepasar Imax
            beep = 2;
            osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
            //Enviamos mensaje a Teraterm
            snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
            osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
            //Pasamoa a estado de alerta
            situacion_guardada = situacion;
            situacion.estado = Medir;
            situacion.estado_medir = Alerta;
          }
          break;
          
          /*---------------------------------------------------
                              MEDIR MODO 3                      
          -----------------------------------------------------*/
          case Modo_3:    // MUESTRA VMAX Y VMIN
          
          /*  GESTIÓN JOYSTICK  */
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){  //Ha habido pulsacion
            if(puls_Joy.tipo_pulsacion == 0){   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Derecha){                            //Derecha
                situacion.estado_medir = Modo_P;
              } else if (puls_Joy.pin_joy == Izquierda){                  //Izquierda
                  situacion.estado_medir = Modo_2;
              } else if (puls_Joy.pin_joy == Arriba){                     //Arriba
                  Imax = 0;
                  Imin = 0;
              } else if (puls_Joy.pin_joy == Abajo){                      //Abajo
                  Vmax = 0;
                  Vmin = 0;
              }
            } else if (puls_Joy.tipo_pulsacion == 1){ //Pulsacion Larga
                beep = 1;
                osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
                if(puls_Joy.pin_joy == Centro){                           //Centro
                  config_s = 0; config_min = 0; config_h = 0;             //Ponemos variables de configuracion a 0
                  situacion.estado = Configuracion;
                  situacion.estado_medir = Modo_1;
                  /*RGB*/
                  configuracion_rgb = (MSG_RGB){.pin = Pin_B, .duracion = Duracion_B, .accion = Parpadear};
                  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                }
              }
          }
          // Temperatura
          medir = I2C_Read_LM75B_Temperatura;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Temperatura, NULL, osWaitForever);
          
          /*  Medicion de Voltaje  */
          medir = I2C_Read_INA_Voltage_Bus;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Voltaje, NULL, osWaitForever);
          Vmax = (Voltaje > Vmax) ? Voltaje : Vmax;
          Vmin = (Voltaje < Vmin) ? Voltaje : Vmin;
          
          /*  LCD PRIMERA LINEA  */
          mensaje_A_LCD.linea = 1;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "%02d:%02d:%02d     T %.1f C",horas,minutos,segundos,Temperatura);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "Vmax:%.2fV  Vmin:%.2fV",Vmax, Vmin);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  COM-PC  */
          snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "%02d:%02d:%02d-->Vmax:%.2fV  Vmin:%.2fV\n\r", horas,minutos,segundos,Vmax, Vmin);
          osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
          if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
            //Enviamos pitido especial por sobrepasar Imax
            beep = 2;
            osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
            //Enviamos mensaje a Teraterm
            snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
            osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
            //Pasamoa a estado de alerta
            situacion_guardada = situacion;
            situacion.estado = Medir;
            situacion.estado_medir = Alerta;
          }
          break;
          
          /*-----------------------------------------------------
                         MEDIR MODO POTENCIA                    
          ------------------------------------------------------*/
          case Modo_P:    // Muestra la potencia
          /*  GESTIÓN JOYSTICK  */
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){  //Ha habido pulsacion
            if(puls_Joy.tipo_pulsacion == 0){   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Derecha){                            //Derecha
                situacion.estado_medir = Modo_t;
              } else if (puls_Joy.pin_joy == Izquierda){                  //Izquierda
                  situacion.estado_medir = Modo_3;
              } else if (puls_Joy.pin_joy == Arriba){                     //Arriba
                  Imax = 0;
                  Imin = 0;
              } else if (puls_Joy.pin_joy == Abajo){                      //Abajo
                  Vmax = 0;
                  Vmin = 0;
              }
            } else if (puls_Joy.tipo_pulsacion == 1){ //Pulsacion Larga
                beep = 1;
                osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Centro){                           //Centro
                  config_s = 0; config_min = 0; config_h = 0;             //Ponemos variables de configuracion a 0
                  situacion.estado = Configuracion;
                  situacion.estado_medir = Modo_1;
                  /*RGB*/
                  configuracion_rgb = (MSG_RGB){.pin = Pin_B, .duracion = Duracion_B, .accion = Parpadear};
                  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                }
              }
          }
          // Temperatura
          medir = I2C_Read_LM75B_Temperatura;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Temperatura, NULL, osWaitForever);
          
          // Potencia
          medir = I2C_Read_INA_P;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Potencia, NULL, osWaitForever);
          
          /*  LCD PRIMERA LINEA  */
          mensaje_A_LCD.linea = 1;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "SBM 2026   T %.1f C", Temperatura);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "%02d:%02d:%02d    P: %.1f mW",horas,minutos,segundos,Potencia);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  COM-PC  */
          snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "%02d:%02d:%02d-->P: %.1f mW\n\r", horas,minutos,segundos,Potencia);
          osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
          if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
            //Enviamos pitido especial por sobrepasar Imax
            beep = 2;
            osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
            //Enviamos mensaje a Teraterm
            snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
            osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
            //Pasamoa a estado de alerta
            situacion_guardada = situacion;
            situacion.estado = Medir;
            situacion.estado_medir = Alerta;
          }
          break;
          
          /*-----------------------------------------------------
                         MEDIR MODO Medida Temporal                    
          ------------------------------------------------------*/
          case Modo_t:
          
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){  //Ha habido pulsacion
            if(puls_Joy.tipo_pulsacion == 0){   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Derecha && medida_temporal_activa == 0){                            //Derecha
                situacion.estado_medir = Modo_Ale;
              } else if (puls_Joy.pin_joy == Izquierda && medida_temporal_activa == 0){                  //Izquierda
                  situacion.estado_medir = Modo_P;
              } else if (puls_Joy.pin_joy == Arriba && medida_temporal_activa == 0){                     //Arriba
                  Imax = 0;
                  Imin = 0;
              } else if (puls_Joy.pin_joy == Abajo && medida_temporal_activa == 0){                      //Abajo
                  Vmax = 0;
                  Vmin = 0;
              } else if(puls_Joy.pin_joy == Centro){                       //Centro
                if(medida_temporal_activa == 1){          //Se esta midiendo y hemos pulsado, paramos medicion
                  medida_temporal_activa = 0;
                  
                } else if(medida_temporal_activa == 0){   //Queremos empezar a medir
                  medida_temporal_activa = 1;
                  voltaje_medio = 0;
                  corriente_media = 0;
                  medidas_realizadas = 0;
                }
              }
            } else if(puls_Joy.tipo_pulsacion == 1 && medida_temporal_activa == 0){ //Pulsacion Larga
              beep = 1;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
              if(puls_Joy.pin_joy == Centro && medida_temporal_activa != 1){                           //Centro
                  config_s = 0; config_min = 0; config_h = 0;             //Ponemos variables de configuracion a 0
                  situacion.estado = Configuracion;
                  situacion.estado_medir = Modo_1;
                  /*RGB*/
                  configuracion_rgb = (MSG_RGB){.pin = Pin_B, .duracion = Duracion_B, .accion = Parpadear};
                  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
              }
            }
          } //Fin if pulsaciones
          
          if(medida_temporal_activa == 1){      //Estamos midiendo
            //Medimos Corriente
//            medir = I2C_Read_INA_Corriente;
//            osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
//            osMessageQueueGet(id_queue_I2C_salida, &Corriente, NULL, osWaitForever);
//            
//            //Medimos Voltaje
//            medir = I2C_Read_INA_Voltage_Bus;
//            osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
//            osMessageQueueGet(id_queue_I2C_salida, &Voltaje, NULL, osWaitForever);
//            
//            //Asignacion de nuevos valores
//            voltaje_medio += Voltaje;
//            corriente_media += Corriente;
//            
//            //Aumentos numero de medidas
//            medidas_realizadas++;
          medir = I2C_Read_INA_P;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Potencia, NULL, osWaitForever);
          
          potencia_media += Potencia;
          medidas_realizadas++;
            
            /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "      Midiendo...");
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          osDelay(800); //Se esperan 800ms para que sumados a los 200ms que se espera por defecta para la acutalizacion del LCD
                        // sumen 1s, pudiendo dar el resultado en mW/s
          } else if(medida_temporal_activa == 0){       //No estamos midiendo, estamos mostrando resultados
            
            /*  LCD SEGUNDA LINEA  */
            mensaje_A_LCD.linea = 2;
            snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "   P: %.2f mW/s", potencia_media/medidas_realizadas);
            osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          }
          
          
          /*  LCD PRIMERA LINEA  */
          mensaje_A_LCD.linea = 1;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "   Medida Temporal");
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
          if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
            //Enviamos pitido especial por sobrepasar Imax
            beep = 2;
            osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
            //Enviamos mensaje a Teraterm
            snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
            osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
            //Pasamoa a estado de alerta
            situacion_guardada = situacion;
            situacion.estado = Medir;
            situacion.estado_medir = Alerta;
          }
          break;
          
          
          /*-----------------------------------------
                  MEDIR MODO CONFIGURACION ALE
          -------------------------------------------*/
          case Modo_Ale:
          /*Gestion pulsaciones*/
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){  //Ha habido pulsacion
            if(puls_Joy.tipo_pulsacion == 0){   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Derecha){                            //Derecha
                situacion.estado_medir = Modo_1;
              } else if (puls_Joy.pin_joy == Izquierda){                  //Izquierda
                  situacion.estado_medir = Modo_t;
              } else if (puls_Joy.pin_joy == Arriba){                     //Arriba
                  Imax_querida += 0.05;
              } else if (puls_Joy.pin_joy == Abajo){                      //Abajo
                  if(Imax_querida > 0){
                    Imax_querida -= 0.05;
                  } else {Imax_querida = 0;}
              } else if(puls_Joy.pin_joy == Centro){                       //Centro Corta
                  //Mandamos a hilo I2C la corriente umbral que queremos
                  Imax_actualizada = Imax_querida;
                  osMessageQueuePut(id_queue_I2C_Ale, &Imax_querida, NULL, osWaitForever);
                  //Decimos a I2C que actualice la corriente umbral, enviada anteriormente
                  medir = I2C_Config_Ale;
                  osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
              }
            } else if(puls_Joy.tipo_pulsacion == 1){ //Pulsacion Larga
              beep = 1;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
              if(puls_Joy.pin_joy == Centro){                           //Centro
                  config_s = 0; config_min = 0; config_h = 0;           //Ponemos variables de configuracion a 0
                  situacion.estado = Configuracion;
                  situacion.estado_medir = Modo_1;
                  /*RGB*/
                  configuracion_rgb = (MSG_RGB){.pin = Pin_B, .duracion = Duracion_B, .accion = Parpadear};
                  osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
              }
            }
          } //Fin if pulsaciones
          
          /*  LCD PRIMERA LINEA  */
          mensaje_A_LCD.linea = 1;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), " Configuracion ALE");
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "    Imax: %.2fmA", Imax_querida);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
          if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
            //Enviamos pitido especial por sobrepasar Imax
            beep = 2;
            osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
            //Enviamos mensaje a Teraterm
            snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
            osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
            //Pasamoa a estado de alerta
            situacion_guardada = situacion;
            situacion.estado = Medir;
            situacion.estado_medir = Alerta;
          }
          break;
          
          /*-----------------------------------------------------------
                          Se ha sobrepasado Imax (ALERTA)
          -------------------------------------------------------------*/
          case Alerta:
          
          medir = I2C_Read_INA_Corriente;
          osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
          osMessageQueueGet(id_queue_I2C_salida, &Corriente, NULL, osWaitForever);
          
          if( Corriente < Imax_actualizada){
            situacion = situacion_guardada;
          } else {
            /*  LCD PRIMERA LINEA  */
            mensaje_A_LCD.linea = 1;
            snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "Se ha superado Imax");
            osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
            /*  LCD SEGUNDA LINEA  */
            mensaje_A_LCD.linea = 2;
            snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "     %.2fmA", Imax_actualizada);
            osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          }
          break;
        } //Fin Switch de Modos de medida
          
        osDelay(200);   // Esperamo un poco para dejar mensajes en LCD
      break;  // Fin Medir
        
      /*-------------------------------------------------------------
                          MODO CONFIGURACION                          
      ---------------------------------------------------------------*/
      case Configuracion:
      switch(situacion.estado_configuracion){
        
        /*-----------------------------------------------------
                    CONFIGURACION DE HORAS
        -------------------------------------------------------*/
        case Config_Horas:                                                      //Configuracion de las horas
          /*GESTION JOYSTICK*/
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){  //Ha habido pulsacion
            
            if(puls_Joy.tipo_pulsacion == 0){                                   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Arriba){                                   //Arriba
                if(config_h < 23){
                  config_h++;
                } else { config_h = 0;}
              } else if(puls_Joy.pin_joy == Abajo){                             //Abajo
                if(config_h > 0){
                  config_h--;
                } else { config_h = 23;}
             } else if(puls_Joy.pin_joy == Derecha){                            //Derecha
                situacion.estado_configuracion = Config_Minutos;
             } else if (puls_Joy.pin_joy == Izquierda){                         //Izquierda
                situacion.estado_configuracion = Config_Segundos;
             } else if(puls_Joy.pin_joy == Centro){                             //Centro Corta, actualizo variables
                segundos = config_s;
                minutos = config_min;
                horas = config_h;
              }
            } else if(puls_Joy.tipo_pulsacion == 1){                            //Pulsacion Larga
              beep = 1;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if (puls_Joy.pin_joy == Centro){                                  //Centro Larga
                situacion.estado = Reposo;
                situacion.estado_configuracion = Config_Horas;
                /*RGB*/
                rgb_enviado = 0;
                configuracion_rgb = (MSG_RGB){.pin = Pin_R, .duracion = Duracion_R, .accion = Parpadear};
                osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                /*I2C*/
                medir = I2C_INA_Power_Down;
                osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
              }
            }
          }
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "     -%02d:%02d:%02d",config_h,config_min,config_s);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
         if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
            //Enviamos pitido especial por sobrepasar Imax
            beep = 2;
            osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
            //Enviamos mensaje a Teraterm
            snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
            osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
            //Pasamoa a estado de alerta
            situacion_guardada = situacion;
            situacion.estado = Medir;
            situacion.estado_medir = Alerta;
          }
        break;
        
        /*----------------------------------------------------
                    CONFIGURACION DE MINUTOS                  
        ------------------------------------------------------*/
        case Config_Minutos:
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){
            
            if(puls_Joy.tipo_pulsacion == 0){                                   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Arriba){                                   //Arriba
                if(config_min < 59){
                  config_min++;
                } else { config_min = 0;}
              } else if(puls_Joy.pin_joy == Abajo){                             //Abajo
                if(config_min > 0){
                  config_min--;
                } else { config_min = 59;}
             } else if(puls_Joy.pin_joy == Derecha){                            //Derecha
                situacion.estado_configuracion = Config_Segundos;
             } else if (puls_Joy.pin_joy == Izquierda){                         //Izquierda
                situacion.estado_configuracion = Config_Horas;
             } else if(puls_Joy.pin_joy == Centro){                             //Centro Corta, actualizo variables
                segundos = config_s;
                minutos = config_min;
                horas = config_h;
              }
            } else if(puls_Joy.tipo_pulsacion == 1){                            //Pulsacion Larga
              beep = 1;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if (puls_Joy.pin_joy == Centro){                                  //Centro Larga
                situacion.estado = Reposo;
                situacion.estado_configuracion = Config_Horas;
                /*RGB*/
                rgb_enviado = 0;
                configuracion_rgb = (MSG_RGB){.pin = Pin_R, .duracion = Duracion_R};
                osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                /*I2C*/
                medir = I2C_INA_Power_Down;
                osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
              }
            }
          }
          
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "     %02d:-%02d:%02d",config_h,config_min,config_s);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
          /*Gestion de ALE si ocurre una interrpcion*/
           if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
              //Enviamos pitido especial por sobrepasar Imax
              beep = 2;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
              //Enviamos mensaje a Teraterm
              snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
              osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
              //Pasamoa a estado de alerta
              situacion_guardada = situacion;
              situacion.estado = Medir;
              situacion.estado_medir = Alerta;
            }
        break;
        
        /*-----------------------------------------------------
                      CONFIGURACION DE SEGUNDOS                 
        -------------------------------------------------------*/
        case Config_Segundos:
          
          if(osMessageQueueGet(id_queue_ThJoy, &puls_Joy, NULL, 100) == osOK){
            
            if(puls_Joy.tipo_pulsacion == 0){                                   //Pulsacion Corta
              beep = 0;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if(puls_Joy.pin_joy == Arriba){                                   //Arriba
                if(config_s < 59){
                  config_s++;
                } else { config_s = 0;}
              } else if(puls_Joy.pin_joy == Abajo){                             //Abajo
                if(config_s > 0){
                  config_s--;
                } else { config_s = 59;}
             } else if(puls_Joy.pin_joy == Derecha){                            //Derecha
                situacion.estado_configuracion = Config_Horas;
             } else if (puls_Joy.pin_joy == Izquierda){                         //Izquierda
                situacion.estado_configuracion = Config_Minutos;
             } else if(puls_Joy.pin_joy == Centro){                             //Centro Corta, actualizo variables
                segundos = config_s;
                minutos = config_min;
                horas = config_h;
              }
            } else if(puls_Joy.tipo_pulsacion == 1){                            //Pulsacion Larga
              beep = 1;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, NULL);
              if (puls_Joy.pin_joy == Centro){                                  //Centro Larga
                situacion.estado = Reposo;
                situacion.estado_configuracion = Config_Horas;
                /*RGB*/
                rgb_enviado = 0;
                configuracion_rgb = (MSG_RGB){.pin = Pin_R, .duracion = Duracion_R};
                osMessageQueuePut(id_queue_RGB, &configuracion_rgb, NULL, osWaitForever);
                /*I2C*/
                medir = I2C_INA_Power_Down;
                osMessageQueuePut(id_queue_I2C_entrada, &medir, NULL, osWaitForever);
              }
            }
          }
          /*  LCD SEGUNDA LINEA  */
          mensaje_A_LCD.linea = 2;
          snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "     %02d:%02d:-%02d",config_h,config_min,config_s);
          osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
          
           /*Gestion de ALE si ocurre una interrpcion*/
           if(osThreadFlagsWait(0x08U, osFlagsWaitAny, 0) == 0x08U){
              //Enviamos pitido especial por sobrepasar Imax
              beep = 2;
              osMessageQueuePut(id_queue_PWM, &beep, NULL, osWaitForever);
              //Enviamos mensaje a Teraterm
              snprintf((char*)msg_Com.mensaje_Com, sizeof(MSG_Com), "Se ha superado Imax\n\r");
              osMessageQueuePut(id_queue_Com, &msg_Com, NULL, osWaitForever);
              //Pasamoa a estado de alerta
              situacion_guardada = situacion;
              situacion.estado = Medir;
              situacion.estado_medir = Alerta;
            }
        break;
      } //Fin switch Configuracion
      
      /*  LCD PRIMERA LINEA  */
      mensaje_A_LCD.linea = 1;
      snprintf((char*)mensaje_A_LCD.Buf, sizeof(mensaje_A_LCD.Buf), "  PROGRAMAR HORA");
      osMessageQueuePut(id_queue_LCD, &mensaje_A_LCD, NULL, osWaitForever);
      
      //osDelay(200);   // Esperamos un poco para dejar mensajes en LCD
      
      break;
    
    } // Fin switch de estados
    
    osDelay(300);
    
  }//Fin Bucle Infinito
}//Fin hilo
