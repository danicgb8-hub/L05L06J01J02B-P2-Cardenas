#ifndef __COM_H
#define __COM_H
  
  //#include <stdlib.h>
  
  int Init_Th_Com (void);
  int Init_Th_Com_test (void);
  
  //En snprintf poner \n para salto de linea y \r para que empiece desde el principio
  // \n\r
  
  typedef struct{
    char mensaje_Com[41];
  }MSG_Com;
  
#endif