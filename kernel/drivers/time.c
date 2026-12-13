#include "time.h"
#include "/opt/limine-projekt/RageOS/kernel/lib/serial.h"

int century_register = 0x00;

int get_update_in_progress_flag()
{
      outb(0x0A, RTC_TIME_ADDRESS);
      return (inb(RTC_TIME_DATA) & 0x80);
}

unsigned char get_RTC_register(int reg)
{
      outb(reg, RTC_TIME_ADDRESS);
      unsigned char val = inb(RTC_TIME_DATA);
      return val;
}

RTC_TIME read_rtc()
{
      RTC_TIME t;

      unsigned char century = 0;
      unsigned char last_second;
      unsigned char last_minute;
      unsigned char last_hour;
      unsigned char last_day;
      unsigned char last_month;
      unsigned char last_year;
      unsigned char last_century;
      unsigned char registerB;

      // Check for not catching the RTC mid-update cycle at bootup
      while (get_update_in_progress_flag())
            ;
      t.second = get_RTC_register(0x00);
      t.minute = get_RTC_register(0x02);
      t.hour = get_RTC_register(0x04);
      t.day = get_RTC_register(0x07);
      t.month = get_RTC_register(0x08);
      t.year = get_RTC_register(0x09);
      if (century_register != 0)
      {
            century = get_RTC_register(century_register);
      }

      do
      {
            last_second = t.second;
            last_minute = t.minute;
            last_hour = t.hour;
            last_day = t.day;
            last_month = t.month;
            last_year = t.year;
            last_century = century;

            // Wait for any active updates to end
            while (get_update_in_progress_flag())
                  ;

            t.second = get_RTC_register(0x00);
            t.minute = get_RTC_register(0x02);
            t.hour = get_RTC_register(0x04);
            t.day = get_RTC_register(0x07);
            t.month = get_RTC_register(0x08);
            t.year = get_RTC_register(0x09);
            if (century_register != 0)
            {
                  century = get_RTC_register(century_register);
            }
            // Loop that the values read match exactly
      } while ((last_second != t.second) || (last_minute != t.minute) || (last_hour != t.hour) ||
               (last_day != t.day) || (last_month != t.month) || (last_year != t.year) ||
               (last_century != century));

      registerB = get_RTC_register(0x0B);

      // Convert BCD to binary values if necessary
      if (!(registerB & 0x04))
      {
            t.second = (t.second & 0x0F) + ((t.second / 16) * 10);
            t.minute = (t.minute & 0x0F) + ((t.minute / 16) * 10);

            unsigned char pm_bit = t.hour & 0x80;
            t.hour &= 0x7F;
            t.hour = (t.hour & 0x0F) + ((t.hour / 16) * 10);
            t.hour |= pm_bit;

            t.day = (t.day & 0x0F) + ((t.day / 16) * 10);
            t.month = (t.month & 0x0F) + ((t.month / 16) * 10);
            t.year = (t.year & 0x0F) + ((t.year / 16) * 10);
            if (century_register != 0)
            {
                  century = (century & 0x0F) + ((century / 16) * 10);
            }
      }

      // Convert 12 hour clock to 24 hour clock
      if (!(registerB & 0x02) && (t.hour & 0x80))
      {
            t.hour = ((t.hour & 0x7F) + 12) % 24;
      }

      // Calculate the full (4-digit) year
      if (century_register != 0)
      {
            t.year += century * 100;
      }
      else
      {
            t.year += (CURRENT_YEAR / 100) * 100;
            if (t.year < CURRENT_YEAR)
                  t.year += 100;
      }

      return t;
}

// waiting Function for the system
void wait_seconds(int waittime)
{
      // Not negative and less than 24 hours (86400 seconds)
      if (waittime < 0 || waittime >= 86400)
      {
            print_serial("Error: Wait time must be between 0 and 86399 seconds.");
            return;
      }

      // getting starting time (tranfrom it into seconds) and save it
      RTC_TIME t_start = read_rtc();
      long start_seconds = (long)t_start.hour * 3600 + (long)t_start.minute * 60 + t_start.second;

      while (true)
      {
            // getting current time and transform everything into secons
            RTC_TIME t_current = read_rtc();
            long current_seconds = (long)t_current.hour * 3600 + (long)t_current.minute * 60 + t_current.second;

            // get elapsed seconds and handle midnight reset
            long elapsed_seconds = (current_seconds - start_seconds + 86400) % 86400;

            if (elapsed_seconds >= waittime)
            {
                  break;
            }

            // CPU Instruction for reducing power
            __asm__ volatile("pause");
      }
}
// Reading the CPU's 64-bit Time Stamp Counter for Scheduler
uint64_t read_tsc(void)
{
      uint32_t lo, hi;
      // Execute rdtsc: stores lower 32 bits in EAX (lo) and upper 32 bits in EDX (hi)
      __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
      // Combining the high and low 32-bit halves into a single 64-bit int
      return ((uint64_t)hi << 32) | lo;
}
