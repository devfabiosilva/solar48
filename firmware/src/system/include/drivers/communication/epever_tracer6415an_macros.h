#ifndef EPEVER_TRACER6415AN_MACROS_H
 #define EPEVER_TRACER6415AN_MACROS_H

#define T "true"
#define F "false"
#define UNKNOWN_STATUS "Unknown status"
#define NORMAL "Normal"
#define ABNORMAL "Abnormal"

#define DECL_STR_ARR(name, ...) char *name[] = {__VA_ARGS__};

#define REAL_FROM_U32_TRACER6415AN_PREC 16
#define RTC_STR_SIZE 16
#define RTC_STR_HOUR_MINUTE_SIZE 5
#define TURN_ON_TIME_X_SZ 7

#define FUNC_AS_JSON(func, text, error_prefix, json_txt, ...) \
char *func##_as_json(char *buf, size_t buf_sz, int *len) \
{ \
  text\
  \
  int len_or_error = snprintf(buf, buf_sz,  \
    json_txt, \
    __VA_ARGS__ \
  ); \
\
  if (len_or_error < 0) { \
    len_or_error = error_prefix##_JSON_UNABLE_TO_PARSE; \
    goto func##_as_json_error; \
  } \
\
  if ((size_t)len_or_error >= buf_sz) { \
    len_or_error = error_prefix##_JSON_BUF_OVERFLOW; \
\
func##_as_json_error: \
    error_handler(len_or_error); \
    len_or_error = 0; \
  } \
\
  buf[len_or_error] = 0; \
\
  if (len) \
    *len = len_or_error; \
\
  return buf; \
}

#endif