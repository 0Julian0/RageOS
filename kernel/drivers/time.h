#ifndef TIME_H_
#define TIME_H_


#include <stdint.h>
#include <stdbool.h>

#define CURRENT_YEAR 2026
// CMOS / Real-Time Clock  I/O Ports
#define RTC_TIME_ADDRESS 0x70
#define RTC_TIME_DATA 0x71


#include "/opt/limine-projekt/RageOS/kernel/lib/io.h"
#include "/opt/limine-projekt/RageOS/kernel/lib/serial.h"


//Struct for the data from the RTC
typedef struct {
    unsigned char second;
    unsigned char minute;
    unsigned char hour;
    unsigned char day;
    unsigned char month;
    unsigned int year;
} RTC_TIME;

//Reading current Time from CMOS RTC 
RTC_TIME read_rtc(void);

//Wating function in seconds
void wait_seconds(int waittime);

// Reading the CPU's 64-bit Time Stamp Counter 
uint64_t read_tsc(void);

#endif
