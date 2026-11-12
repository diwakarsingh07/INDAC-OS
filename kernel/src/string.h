#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

#ifndef va_start
typedef __builtin_va_list va_list;
#define va_start(v, l) __builtin_va_start(v, l)
#define va_end(v)      __builtin_va_end(v)
#define va_arg(v, l)   __builtin_va_arg(v, l)
#define va_copy(d, s)  __builtin_va_copy(d, s)
#endif

// Memory utilities
void* memset(void* dest, int val, size_t count);
void* memcpy(void* restrict dest, const void* restrict src, size_t n);
void* memmove(void* dest, const void* src, size_t n);
int   memcmp(const void* s1, const void* s2, size_t n);
void* memchr(const void* s, int c, size_t n);

// String inspection & comparison
size_t strlen(const char* str);
int    strcmp(const char* s1, const char* s2);
int    strncmp(const char* s1, const char* s2, size_t n);
char*  strchr(const char* s, int c);
char*  strrchr(const char* s, int c);
char*  strstr(const char* haystack, const char* needle);

// String copying & concatenation
char*  strcpy(char* dest, const char* src);
char*  strncpy(char* dest, const char* src, size_t n);
char*  strcat(char* dest, const char* src);
char*  strncat(char* dest, const char* src, size_t n);

// Numeric conversions
int    atoi(const char* str);
long   strtol(const char* nptr, char** endptr, int base);
unsigned long strtoul(const char* nptr, char** endptr, int base);
void   itoa(int value, char* str, int base);
void   itoa_pad(int value, char* str, int base, int padding);

// Formatted string generation (pure-integer)
int    sprintf(char* str, const char* format, ...);
int    snprintf(char* str, size_t size, const char* format, ...);
int    vsprintf(char* str, const char* format, va_list ap);
int    vsnprintf(char* str, size_t size, const char* format, va_list ap);
