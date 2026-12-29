#ifndef DATE_UTILS_H
#define DATE_UTILS_H

#include "common.h"

Date get_current_date(void);

bool is_valid_date(Date d);

bool is_leap_year(int year);

int get_days_in_month(int month, int year);

long date_to_days(Date d);

long days_between(Date d1, Date d2);

int compare_dates(Date d1, Date d2);

Date add_shelf_life(Date mfg, int val, const char *unit);

void format_date(Date d, char *buffer, size_t buf_size);

bool parse_date(const char *str, Date *d);

#endif
