
#pragma once

#include <fcntl.h>
#include <sys/stat.h>

int openUtf8(const char *utf8Filename, int oflag);
int openUtf8(const char *utf8Filename, int oflag, int pmode);
int deleteFileUtf8(const char *utf8Filename);
int closeFileHandle(int fd);
