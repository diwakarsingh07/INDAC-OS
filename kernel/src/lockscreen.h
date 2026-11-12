#ifndef LOCKSCREEN_H
#define LOCKSCREEN_H

#include <stdint.h>

void lockscreen_init(void);
void lockscreen_handle_key(char c);

// Used by the system to know if the lockscreen is active
extern int lockscreen_active;

#endif
