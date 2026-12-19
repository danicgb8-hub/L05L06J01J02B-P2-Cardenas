#ifndef __PRINCIPAL_H
#define __PRINCIPAL_H
  
  #include "i2c_bus.h"
  #include "mod_LCD.h"
  #include "ThJoy.h"
  #include "rgb.h"
  #include "com.h"
  
  int Init_Th_Principal(void);
  
  typedef enum{
    Reposo = 0x01,
    Medir = 0x02,
    Configuracion = 0x03
  }Estado;
  
  typedef enum{
    Modo_1 = 0x01,
    Modo_2 = 0x02,
    Modo_3 = 0x03,
    Modo_P = 0x04,
    Modo_t = 0x05,
    Modo_Ale = 0x06,
    Alerta = 0x07
  }Medida;    //Solo se usara cuando estemos en el modo medida
  
  typedef enum{
    Config_Horas = 0x01,
    Config_Minutos = 0x02,
    Config_Segundos = 0x03
  }Config;
  
  typedef struct{
    Estado estado;
    Medida estado_medir;
    Config estado_configuracion;
  }Situacion;
  
#endif