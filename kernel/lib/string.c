#include "string.h"

char *strcpy(char *dest, const char *src, size_t max_len)
{
    if (max_len == 0)
        return dest;

    char *start = dest;
    size_t i = 0;

    // max length limit
    while (src[i] != '\0' && i < max_len - 1)
    {
        dest[i] = src[i];
        i++;
    }

    // Null-terminator at the end of the string
    dest[i] = '\0';

    return start;
}

int strlen(char *str)
{
    int length = 0;
    while (*str != '\0')
    {
        length++;
        str++;
    }
    return length;
}

bool strequal(char *str1, char *str2)
{
    while (*str1 == *str2)
    {
        if (*str1 == '\0' || *str2 == '\0')
        {
            break;
        }
        str1++;
        str2++;
    }
    if (*str1 != '\0' || *str2 != '\0')
    {
        return false;
    }
    return true;
}

int strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}
void intToStr(int number, int strSize, char *str)
{
    if (strSize <= 0)
    {
        return;
    }

    char temp[16];
    int tempIndex = 0;
    bool isNegative = false;
    unsigned int uNumber;

    if (number < 0)
    {
        isNegative = true;
        uNumber = (unsigned int)(-(number + 1)) + 1;
    }
    else
    {
        uNumber = (unsigned int)number;
    }

    do
    {
        temp[tempIndex++] = (char)((uNumber % 10) + '0');
        uNumber /= 10;
    } while (uNumber > 0);

    if (isNegative)
    {
        temp[tempIndex++] = '-';
    }

    int outIndex = 0;
    while (tempIndex > 0 && outIndex < strSize - 1)
    {
        str[outIndex++] = temp[--tempIndex];
    }

    str[outIndex] = '\0';
}


char intToChar(int i) {
    return i + 48;
}


const char *searchSubstring(const char *haystack, const char *needle)
{
    for (const char *p = haystack; !(*p == '\0'); ++p)
    {
        if (*p == *needle)
        {
            int counter = 0;
            for (const char *q = needle; !(*q == '\0') && !(*(p + counter) == '\0'); ++q)
            {
                if (!(*q == *(p + counter)))
                {
                    break;
                }
                else if (*q == *(p + counter) && *(q + 1) == '\0')
                {
                    return p;
                }
                counter++;
            }
        }
    }
    return NULL;
}
