/*
 * File:   newmainXC16.c
 * Author: Jeffrey Schweigler
 *
 * Created on June 3, 2016, 6:52 PM
 */

#include "xc.h"
#include "pic24_all.h"

#define BUFSIZE (200)
uint8_t locked = 0;

#define MAG_A (_LATB2)
#define MAG_B (_LATB3)
#define MAG_C (_LATB4)
#define MAG_D (_LATB5)

/*
 *Stride Angle 5.625° and Gear ratio is 64,
 * So number of steps in 1 Revolution is:
 * (360 / angle) * gear ratio = steps
 * (360 / 5.625) * 64         = 4096
 * With full stepping it seems you have to divide it by two after?
 * Steps = 4096 / 2 = 2048
*/
#define FULL_REVOLUTION (((360 / 5.625) * 64) / 2)
#define HALF_REVOLUTION (FULL_REVOLUTION / 2)
#define QUARTER_REVOLUTION (FULL_REVOLUTION / 4)
#define STEP_DELAY_US (10000)

#define NETWORK_NAME ("D88010")
#define NETWORK_PASS ("261741160")

void configPIC(void) {
    configClock();
    configUART1(9600);
    configUART2(115200);
    __delay_ms(3000);
    __C30_UART = 1;
    outString("\r\nProgram started.\n");
}

void configWifi(void) {
    __C30_UART = 2;
    
    outString("AT+RST\r\n");
    __delay_ms(10000);
    outString("AT+CWMODE=3\r\n");
    __delay_ms(1000);
    outString("AT+CWJAP=\"" + NETWORK_NAME+ "\",\"" + NETWORK_PASS + "\"\r\n");
    __delay_ms(10000);
    outString("AT+CIPMUX=1\r\n");
    __delay_ms(1000);
    outString("AT+CIPSERVER=1,80\r\n");
    __delay_ms(1000);
    
    __C30_UART = 1;
    outString("Waiting for connection on port 80...\n");
}

void configMotor(void) {
    _TRISB2 = 0;
    _TRISB3 = 0;
    _TRISB4 = 0;
    _TRISB5 = 0;
}

void toggleMotor(unsigned int steps) {
    unsigned int i = 1;
    while (--steps > 0) {
        if (locked) {
            if (i == 1) {
                MAG_A = 1;
                MAG_B = 0;
                MAG_C = 0;
                MAG_D = 1;
            }
            if (i == 2) {
                MAG_A = 0;
                MAG_B = 0;
                MAG_C = 1;
                MAG_D = 1;
            }
            if (i == 3) {
                MAG_A = 0;
                MAG_B = 1;
                MAG_C = 1;
                MAG_D = 0;
            }
            if (i == 4) {
                MAG_A = 1;
                MAG_B = 1;
                MAG_C = 0;
                MAG_D = 0;
            }
        } else {
            if (i == 1) {
                MAG_A = 1;
                MAG_B = 1;
                MAG_C = 0;
                MAG_D = 0;
            }
            if (i == 2) {
                MAG_A = 0;
                MAG_B = 1;
                MAG_C = 1;
                MAG_D = 0;
            }
            if (i == 3) {
                MAG_A = 0;
                MAG_B = 0;
                MAG_C = 1;
                MAG_D = 1;
            }
            if (i == 4) {
                MAG_A = 1;
                MAG_B = 0;
                MAG_C = 0;
                MAG_D = 1;
            }
        }

        // Wait a bit
        __delay_us(STEP_DELAY_US);
        
        // Increment sequence
        i++;
        if (i == 5)
            i = 1;
    }
    MAG_A = 0;
    MAG_B = 0;
    MAG_C = 0;
    MAG_D = 0;
}

uint16_t getHttpRequest(char *psz_buff, uint16_t u16_maxCount) {
  uint8_t u8_c;
  uint16_t u16_i;
  int terminatorCnt = 0;

  if (!u16_maxCount)
      return 0;
  
  u16_i = 0;
  for (u16_i = 0; u16_i < u16_maxCount; u16_i++) {
    u8_c = inChar();
    if (u8_c == 0x0a) {
        if (terminatorCnt == 3)
            break;
        terminatorCnt++;
    }
    *psz_buff = u8_c; // save character
    psz_buff++;
  }
  *psz_buff = 0; // stop reading, terminate, return characters read.
  return(u16_i);
}

int main(void) {
    uint8_t inLen;
    uint8_t i;
    char inStr[BUFSIZE + 1];
    uint8_t isDoorCommand = 0;
    
    configPIC();
    configWifi();
    configMotor();
    
    while (1) {
        isDoorCommand = 0;
        
        __C30_UART = 2;
        inLen = getHttpRequest(inStr, BUFSIZE);
        
        if (inLen > 0) {
            //__C30_UART = 1;
            //outString(inStr);
            
            for (i = 0; i < inLen-3; i++) {
                if (inStr[i] == 'd'
                    && inStr[i+1] == 'o'
                    && inStr[i+2] == 'o'
                    && inStr[i+3] == 'r'
                ) {
                    isDoorCommand = 1;
                    break;
                }
            }
            
            // Toggle lock
            if (isDoorCommand) {
                __C30_UART = 1;
                outString("Toggle door command received.\n");
                locked = !locked;
                toggleMotor(HALF_REVOLUTION);
            }

            // Start sending
            __C30_UART = 2;
            outString("AT+CIPSEND=0,11\r\n");
            __delay_ms(1000);

            // Send html response text
            if (locked) {
                outString("<html>Lock opened</html>");
            } else {
                outString("<html>Lock closed</html>");
            }

            // Stop sending
            __delay_ms(500);
            outString("AT+CIPCLOSE=0\r\n");
            
            __C30_UART = 1;
            outString("Sent response\n");
        }
    }
    
    return 0;
}
