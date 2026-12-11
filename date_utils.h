#ifndef DATE_UTILS_H
#define DATE_UTILS_H

#include "common.h"

// Get the current system date
Date get_current_date(void);

// Validate a date
bool is_valid_date(Date d);

// Check if a year is a leap year
bool is_leap_year(int year);

// Get the number of days in a specific month of a year
int get_days_in_month(int month, int year);

// Convert a date to absolute days since an epoch (e.g., year 1 AD)
long date_to_days(Date d);

// Calculate days between two dates (d2 - d1)
long days_between(Date d1, Date d2);

// Compare two dates: returns -1 if d1 < d2, 0 if d1 == d2, 1 if d1 > d2
int compare_dates(Date d1, Date d2);

// Add shelf life (days/months/years) to a date to get expiry date
Date add_shelf_life(Date mfg, int val, const char *unit);

// Format date to string "YYYY-MM-DD"
void format_date(Date d, char *buffer, size_t buf_size);

// Parse date from string "YYYY-MM-DD"
bool parse_date(const char *str, Date *d);

#endif // DATE_UTILS_H
