#include "date_utils.h"

Date get_current_date(void) {
    time_t t = time(NULL);
    struct tm *tm_info = localtime(&t);
    Date d;
    d.day = tm_info->tm_mday;
    d.month = tm_info->tm_mon + 1;
    d.year = tm_info->tm_year + 1900;
    return d;
}

bool is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int get_days_in_month(int month, int year) {
    static const int days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month < 1 || month > 12) return 0;
    if (month == 2 && is_leap_year(year)) return 29;
    return days[month - 1];
}

bool is_valid_date(Date d) {
    if (d.year < 1900 || d.year > 2100) return false;
    if (d.month < 1 || d.month > 12) return false;
    return d.day >= 1 && d.day <= get_days_in_month(d.month, d.year);
}

long date_to_days(Date d) {
    long days = 0;
    int y;
    for (y = 1; y < d.year; y++) {
        days += is_leap_year(y) ? 366 : 365;
    }
    int m;
    for (m = 1; m < d.month; m++) {
        days += get_days_in_month(m, d.year);
    }
    days += d.day;
    return days;
}

long days_between(Date d1, Date d2) {
    return date_to_days(d2) - date_to_days(d1);
}

int compare_dates(Date d1, Date d2) {
    if (d1.year < d2.year) return -1;
    if (d1.year > d2.year) return 1;
    if (d1.month < d2.month) return -1;
    if (d1.month > d2.month) return 1;
    if (d1.day < d2.day) return -1;
    if (d1.day > d2.day) return 1;
    return 0;
}

Date add_shelf_life(Date mfg, int val, const char *unit) {
    Date exp = mfg;
    if (strcmp(unit, "Days") == 0) {
        for (int i = 0; i < val; i++) {
            if (++exp.day > get_days_in_month(exp.month, exp.year)) {
                exp.day = 1;
                if (++exp.month > 12) {
                    exp.month = 1;
                    exp.year++;
                }
            }
        }
    } else if (strcmp(unit, "Months") == 0) {
        int total_months = exp.month - 1 + val;
        exp.year += total_months / 12;
        exp.month = (total_months % 12) + 1;
        int max_d = get_days_in_month(exp.month, exp.year);
        if (exp.day > max_d) exp.day = max_d;
    } else if (strcmp(unit, "Years") == 0) {
        exp.year += val;
        int max_d = get_days_in_month(exp.month, exp.year);
        if (exp.day > max_d) exp.day = max_d;
    }
    return exp;
}

void format_date(Date d, char *buffer, size_t buf_size) {
    snprintf(buffer, buf_size, "%04d-%02d-%02d", d.year, d.month, d.day);
}

bool parse_date(const char *str, Date *d) {
    int y, m, day;
    if (sscanf(str, "%d-%d-%d", &y, &m, &day) != 3) {
        return false;
    }
    Date temp = {day, m, y};
    if (!is_valid_date(temp)) {
        return false;
    }
    *d = temp;
    return true;
}
