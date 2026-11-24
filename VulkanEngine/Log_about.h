#ifndef _LOG_ABOUT_H
#define _LOG_ABOUT_H
//#pragma once

#define LOG_INFO(msg)    "\033[34m\033[1m[*] \033[0m" msg
#define LOG_SUCCESS(msg) "\033[32m\033[1m[+] " msg "\033[0m"
#define LOG_ERROR(msg)   "\033[31m\033[1m[x] " msg "\033[0m"

#define CHECK(func, msg) if(func) {SDL_Log(LOG_ERROR(msg));}

#endif // !_LOG_ABOUT_H