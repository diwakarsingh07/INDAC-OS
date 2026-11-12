#include "rtc.h"
#include "io.h"

#define CMOS_ADDRESS 0x70
#define CMOS_DATA    0x71

static int get_update_in_progress_flag(void) {
    outb(CMOS_ADDRESS, 0x0A);
    return (inb(CMOS_DATA) & 0x80);
}

static uint8_t get_rtc_register(int reg) {
    outb(CMOS_ADDRESS, reg);
    return inb(CMOS_DATA);
}

void rtc_init(void) {
    // Basic RTC initialization if needed
}

void rtc_read_datetime(datetime_t* dt) {
    uint8_t second, minute, hour, day, month, year;
    uint8_t last_second, last_minute, last_hour, last_day, last_month, last_year;
    uint8_t registerB;

    // Wait until the RTC is not updating
    while (get_update_in_progress_flag());

    second = get_rtc_register(0x00);
    minute = get_rtc_register(0x02);
    hour = get_rtc_register(0x04);
    day = get_rtc_register(0x07);
    month = get_rtc_register(0x08);
    year = get_rtc_register(0x09);

    do {
        last_second = second;
        last_minute = minute;
        last_hour = hour;
        last_day = day;
        last_month = month;
        last_year = year;

        while (get_update_in_progress_flag());

        second = get_rtc_register(0x00);
        minute = get_rtc_register(0x02);
        hour = get_rtc_register(0x04);
        day = get_rtc_register(0x07);
        month = get_rtc_register(0x08);
        year = get_rtc_register(0x09);
    } while ((last_second != second) || (last_minute != minute) || 
             (last_hour != hour) || (last_day != day) || 
             (last_month != month) || (last_year != year));

    registerB = get_rtc_register(0x0B);

    // Convert BCD to binary values if necessary
    if (!(registerB & 0x04)) {
        second = (second & 0x0F) + ((second / 16) * 10);
        minute = (minute & 0x0F) + ((minute / 16) * 10);
        hour = ((hour & 0x0F) + (((hour & 0x70) / 16) * 10)) | (hour & 0x80);
        day = (day & 0x0F) + ((day / 16) * 10);
        month = (month & 0x0F) + ((month / 16) * 10);
        year = (year & 0x0F) + ((year / 16) * 10);
    }

    // Convert 12 hour clock to 24 hour clock if necessary
    if (!(registerB & 0x02) && (hour & 0x80)) {
        hour = ((hour & 0x7F) + 12) % 24;
    }

    dt->second = second;
    dt->minute = minute;
    dt->hour = hour;
    dt->day = day;
    dt->month = month;
    
    // Add base century (adjust later if we read Century register)
    dt->year = 2000 + year; 
    
    // Apply Timezone Offset: IST is UTC + 5:30
    dt->minute += 30;
    if (dt->minute >= 60) {
        dt->minute -= 60;
        dt->hour += 1;
    }
    
    dt->hour += 5;
    if (dt->hour >= 24) {
        dt->hour -= 24;
        dt->day += 1;
        
        // Simple day rollover (assumes 30-day months for now, since building a full calendar library is complex)
        // A full calendar lib can be added later if needed.
        int days_in_month = 31;
        if (dt->month == 4 || dt->month == 6 || dt->month == 9 || dt->month == 11) days_in_month = 30;
        if (dt->month == 2) days_in_month = (dt->year % 4 == 0) ? 29 : 28;
        
        if (dt->day > days_in_month) {
            dt->day = 1;
            dt->month += 1;
            if (dt->month > 12) {
                dt->month = 1;
                dt->year += 1;
            }
        }
    }
}
