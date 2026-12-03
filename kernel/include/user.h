#ifndef USER_H
#define USER_H

// pid, -1 out of memory or slots, -2 no program with that name
int user_spawn(const char *name);

#endif
