#include "string.h"

int strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

int strncmp(const char* s1, const char* s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (s1[i] != s2[i]) {
            return (unsigned char)s1[i] - (unsigned char)s2[i];
        }
        if (s1[i] == '\0') {
            return 0;
        }
    }
    return 0;
}

size_t strlen(const char* str) {
    size_t len = 0;
    while (str[len]) {
        len++;
    }
    return len;
}

char* strchr(const char* s, int c) {
    char ch = (char)c;
    while (*s) {
        if (*s == ch) {
            return (char*)s;
        }
        s++;
    }
    if (ch == '\0') {
        return (char*)s;
    }
    return NULL;
}

char* strrchr(const char* s, int c) {
    char ch = (char)c;
    const char* last = NULL;
    while (*s) {
        if (*s == ch) {
            last = s;
        }
        s++;
    }
    if (ch == '\0') {
        return (char*)s;
    }
    return (char*)last;
}

char* strstr(const char* haystack, const char* needle) {
    if (!*needle) return (char*)haystack;
    for (; *haystack; haystack++) {
        if (*haystack == *needle) {
            const char* h = haystack;
            const char* n = needle;
            while (*h && *n && (*h == *n)) {
                h++;
                n++;
            }
            if (!*n) {
                return (char*)haystack;
            }
        }
    }
    return NULL;
}

char* strcpy(char* dest, const char* src) {
    char* d = dest;
    while ((*d++ = *src++) != '\0') {}
    return dest;
}

char* strncpy(char* dest, const char* src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    for (; i < n; i++) {
        dest[i] = '\0';
    }
    return dest;
}

char* strcat(char* dest, const char* src) {
    char* d = dest;
    while (*d) d++;
    while ((*d++ = *src++) != '\0') {}
    return dest;
}

char* strncat(char* dest, const char* src, size_t n) {
    char* d = dest;
    while (*d) d++;
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++) {
        *d++ = src[i];
    }
    *d = '\0';
    return dest;
}

void* memchr(const void* s, int c, size_t n) {
    const unsigned char* p = (const unsigned char*)s;
    unsigned char ch = (unsigned char)c;
    for (size_t i = 0; i < n; i++) {
        if (p[i] == ch) return (void*)(p + i);
    }
    return NULL;
}

static inline int isspace_char(char c) {
    return (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v');
}

static inline int char_to_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}

unsigned long strtoul(const char* nptr, char** endptr, int base) {
    const char* s = nptr;
    while (isspace_char(*s)) s++;
    
    int neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    } else if (*s == '+') {
        s++;
    }
    
    if (base == 0) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            base = 16;
            s += 2;
        } else if (s[0] == '0') {
            base = 8;
            s++;
        } else {
            base = 10;
        }
    } else if (base == 16) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            s += 2;
        }
    }
    
    unsigned long result = 0;
    const char* start = s;
    while (*s) {
        int val = char_to_val(*s);
        if (val < 0 || val >= base) break;
        result = result * (unsigned long)base + (unsigned long)val;
        s++;
    }
    
    if (s == start && endptr) {
        *endptr = (char*)nptr;
        return 0;
    }
    
    if (endptr) *endptr = (char*)s;
    return neg ? (unsigned long)(-(long)result) : result;
}

long strtol(const char* nptr, char** endptr, int base) {
    const char* s = nptr;
    while (isspace_char(*s)) s++;
    
    int neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    } else if (*s == '+') {
        s++;
    }
    
    if (base == 0) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            base = 16;
            s += 2;
        } else if (s[0] == '0') {
            base = 8;
            s++;
        } else {
            base = 10;
        }
    } else if (base == 16) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            s += 2;
        }
    }
    
    long result = 0;
    const char* start = s;
    while (*s) {
        int val = char_to_val(*s);
        if (val < 0 || val >= base) break;
        result = result * (long)base + (long)val;
        s++;
    }
    
    if (s == start && endptr) {
        *endptr = (char*)nptr;
        return 0;
    }
    
    if (endptr) *endptr = (char*)s;
    return neg ? -result : result;
}

int atoi(const char* str) {
    return (int)strtol(str, NULL, 10);
}

// Reverses a string (helper for itoa)
static void reverse(char* str, int length) {
    int start = 0;
    int end = length - 1;
    while (start < end) {
        char temp = str[start];
        str[start] = str[end];
        str[end] = temp;
        start++;
        end--;
    }
}

// Convert integer to string
void itoa(int value, char* str, int base) {
    int i = 0;
    int isNegative = 0;

    if (value == 0) {
        str[i++] = '0';
        str[i] = '\0';
        return;
    }

    if (value < 0 && base == 10) {
        isNegative = 1;
        value = -value;
    }

    while (value != 0) {
        int rem = value % base;
        str[i++] = (rem > 9) ? (rem - 10) + 'a' : rem + '0';
        value = value / base;
    }

    if (isNegative) {
        str[i++] = '-';
    }

    str[i] = '\0';
    reverse(str, i);
}

// Convert integer to string with zero-padding (e.g. for "09" minutes)
void itoa_pad(int value, char* str, int base, int padding) {
    itoa(value, str, base);
    
    int len = 0;
    while (str[len] != '\0') len++;
    
    if (len < padding) {
        int shift = padding - len;
        for (int i = len; i >= 0; i--) {
            str[i + shift] = str[i];
        }
        for (int i = 0; i < shift; i++) {
            str[i] = '0';
        }
    }
}

static void put_char_buf(char* buf, size_t size, size_t* written, char c) {
    if (buf && size > 0 && *written + 1 < size) {
        buf[*written] = c;
    }
    (*written)++;
}

int vsnprintf(char* str, size_t size, const char* format, va_list ap) {
    size_t written = 0;
    if (!format) {
        if (str && size > 0) str[0] = '\0';
        return 0;
    }

    const char* p = format;
    while (*p) {
        if (*p != '%') {
            put_char_buf(str, size, &written, *p++);
            continue;
        }
        p++; // skip '%'
        
        if (*p == '%') {
            put_char_buf(str, size, &written, '%');
            p++;
            continue;
        }

        // Flags
        int zero_pad = 0;
        int left_align = 0;
        while (*p == '0' || *p == '-') {
            if (*p == '0') zero_pad = 1;
            if (*p == '-') left_align = 1;
            p++;
        }
        if (left_align) zero_pad = 0;

        // Width
        int width = 0;
        while (*p >= '0' && *p <= '9') {
            width = width * 10 + (*p - '0');
            p++;
        }

        // Precision
        int precision = -1;
        if (*p == '.') {
            p++;
            precision = 0;
            while (*p >= '0' && *p <= '9') {
                precision = precision * 10 + (*p - '0');
                p++;
            }
        }

        // Length modifier (l, ll, z)
        int is_long = 0;
        int is_long_long = 0;
        if (*p == 'l') {
            p++;
            if (*p == 'l') {
                is_long_long = 1;
                p++;
            } else {
                is_long = 1;
            }
        } else if (*p == 'z') {
            is_long = (sizeof(size_t) == sizeof(long));
            p++;
        }

        char spec = *p++;
        if (spec == 'c') {
            char c = (char)va_arg(ap, int);
            put_char_buf(str, size, &written, c);
        } else if (spec == 's') {
            const char* s = va_arg(ap, const char*);
            if (!s) s = "(null)";
            int len = 0;
            while (s[len] && (precision < 0 || len < precision)) len++;
            
            if (!left_align) {
                for (int i = len; i < width; i++) {
                    put_char_buf(str, size, &written, ' ');
                }
            }
            for (int i = 0; i < len; i++) {
                put_char_buf(str, size, &written, s[i]);
            }
            if (left_align) {
                for (int i = len; i < width; i++) {
                    put_char_buf(str, size, &written, ' ');
                }
            }
        } else if (spec == 'd' || spec == 'i') {
            long long val;
            if (is_long_long) val = va_arg(ap, long long);
            else if (is_long) val = va_arg(ap, long);
            else val = va_arg(ap, int);

            unsigned long long uval;
            int is_neg = 0;
            if (val < 0) {
                is_neg = 1;
                uval = -(unsigned long long)val;
            } else {
                uval = (unsigned long long)val;
            }

            char num_buf[32];
            int n_len = 0;
            if (uval == 0) {
                num_buf[n_len++] = '0';
            } else {
                while (uval > 0) {
                    num_buf[n_len++] = '0' + (uval % 10);
                    uval /= 10;
                }
            }
            int total_len = n_len + (is_neg ? 1 : 0);
            
            if (!left_align && !zero_pad) {
                for (int i = total_len; i < width; i++) put_char_buf(str, size, &written, ' ');
            }
            if (is_neg) put_char_buf(str, size, &written, '-');
            if (!left_align && zero_pad) {
                for (int i = total_len; i < width; i++) put_char_buf(str, size, &written, '0');
            }
            for (int i = n_len - 1; i >= 0; i--) {
                put_char_buf(str, size, &written, num_buf[i]);
            }
            if (left_align) {
                for (int i = total_len; i < width; i++) put_char_buf(str, size, &written, ' ');
            }
        } else if (spec == 'u' || spec == 'x' || spec == 'X' || spec == 'p') {
            unsigned long long uval;
            int base = 10;
            int hex_upper = (spec == 'X');
            int is_ptr = (spec == 'p');

            if (is_ptr) {
                uval = (uintptr_t)va_arg(ap, void*);
                base = 16;
            } else if (spec == 'x' || spec == 'X') {
                base = 16;
                if (is_long_long) uval = va_arg(ap, unsigned long long);
                else if (is_long) uval = va_arg(ap, unsigned long);
                else uval = va_arg(ap, unsigned int);
            } else {
                if (is_long_long) uval = va_arg(ap, unsigned long long);
                else if (is_long) uval = va_arg(ap, unsigned long);
                else uval = va_arg(ap, unsigned int);
            }

            char num_buf[32];
            int n_len = 0;
            if (uval == 0) {
                num_buf[n_len++] = '0';
            } else {
                while (uval > 0) {
                    int rem = (int)(uval % base);
                    if (rem < 10) num_buf[n_len++] = '0' + rem;
                    else num_buf[n_len++] = (hex_upper ? 'A' : 'a') + (rem - 10);
                    uval /= base;
                }
            }

            int total_len = n_len + (is_ptr ? 2 : 0);
            if (!left_align && !zero_pad) {
                for (int i = total_len; i < width; i++) put_char_buf(str, size, &written, ' ');
            }
            if (is_ptr) {
                put_char_buf(str, size, &written, '0');
                put_char_buf(str, size, &written, 'x');
            }
            if (!left_align && zero_pad) {
                for (int i = total_len; i < width; i++) put_char_buf(str, size, &written, '0');
            }
            for (int i = n_len - 1; i >= 0; i--) {
                put_char_buf(str, size, &written, num_buf[i]);
            }
            if (left_align) {
                for (int i = total_len; i < width; i++) put_char_buf(str, size, &written, ' ');
            }
        } else {
            put_char_buf(str, size, &written, spec);
        }
    }

    if (str && size > 0) {
        if (written < size) {
            str[written] = '\0';
        } else {
            str[size - 1] = '\0';
        }
    }

    return (int)written;
}

int snprintf(char* str, size_t size, const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(str, size, format, ap);
    va_end(ap);
    return ret;
}

int vsprintf(char* str, const char* format, va_list ap) {
    return vsnprintf(str, (size_t)-1, format, ap);
}

int sprintf(char* str, const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(str, (size_t)-1, format, ap);
    va_end(ap);
    return ret;
}
