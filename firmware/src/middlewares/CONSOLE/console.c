#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <usb_io.h>
#include <stdlib.h>
#include <errno.h>
#include <rtc.h>
#include <types.h>
#include <time.h>
#include <cpu.h>
#include <sensors.h>
#include <process.h>
#include <solar48_config.h>
#include <usbd_def.h>
#include <watchdog.h>
#include <hal_usb.h>
#include <rs485.h>

#ifdef WITH_EPEVER_IP_2000
#include <drivers/communication/epever_ip2000.h>
#endif

#ifdef EPEVER_TRACER6415AN
 #include <drivers/communication/epever_tracer6415an.h>
#endif

//dmesg -w
//sudo modprobe usbmon
//sudo cat /sys/kernel/debug/usb/usbmon/1u
// lsusb -d 0483:5740 -v | grep -iE 'manufacturer|product|serial'
// GDB target remote :3333
//info registers
//monitor reset halt
//p panic_irq

extern int cdc_transmit_is_busy();

#define ARG_COMPARE(cst_chr, arg) (strncmp(cst_chr, argc_max_vec[arg], sizeof(cst_chr))==0)
#define ARG_MAX_VEC_SZ (size_t)32 // Max argument list
#define ARGUMENT_BUFFER_MAX_SIZE (size_t)384 // Max buffer size
static char *argc_max_vec[ARG_MAX_VEC_SZ];
static char argument_buffer[ARGUMENT_BUFFER_MAX_SIZE];
#define MAX_VEC_END argc_max_vec[ARG_MAX_VEC_SZ - 1]
#define MAX_BUF_END argument_buffer[ARGUMENT_BUFFER_MAX_SIZE -2]
static uint16_t build_argc(char *argument);

#define COMP_ARGUMENT_COMMAND(cmd) \
  if (strncmp(#cmd, argument_buffer, sizeof(#cmd))) {\
    usb_printf("\nInvalid command. Did you mean \"%s\"?\n", #cmd);\
    return;\
  }

#define CMD_BEGIN_ARG(name) \
void name##_cmd(char *argument) \
{\
  uint16_t argc = build_argc(argument);\
\
  COMP_ARGUMENT_COMMAND(name)

#define CMD_BEGIN_NOARG(name) \
void name##_cmd(char *argument) \
{\
  uint16_t argc = build_argc(argument);\
\
  COMP_ARGUMENT_COMMAND(name) \
\
  if (argc) {\
    usb_printf("\n\nToo many arguments: %d. No arguments expected\n\n", (int)argc);\
    return;\
  }

#define CMD_END }

static void print_date(SOLAR48_DATE *sd, uint32_t *timestamp)
{
  get_solar48_date(sd, timestamp);

  usb_printf("\n\n=== SOLAR48 SYSTEM TIME ===\n\n\tDATE (weekday YEAR/MONTH/DAY): %s %d/%d/%d\n\tTIME hh:mm:ss: %d:%d:%d\n\n",\
    get_day_str1((int)sd->week_day), (int)sd->year, (int)sd->month, (int)sd->day, (int)sd->hour, (int)sd->minute, (int)sd->second);
}

// 0 if success, else error
static int has_longint_error(long int *val, char *this_argument, char *argument_name)
{
  if (!is_string_number(this_argument)) {
    usb_printf("\n\nNot a number: %s = %s\n\n", argument_name, this_argument);
    return -1;
  }

  errno = 0;
  *val = strtol((const char *)this_argument, NULL, 10);

  if (errno)
    usb_printf("\n\nError: %d. Invalid number %s = %s\n\n", (int)errno, argument_name, this_argument);

  return (int)errno;
}

CMD_BEGIN_ARG(setdate)
  if (argc == 0) {
    usb_printf("\n\n=== TIME SETTINGS ===\n\n\tsetdate:\n\tUSAGE: setdate YEAR MONTH DAY HH mm ss\n\n");
    return;
  }

  if (argc < 3) {
    usb_printf("\n\nMissing parameters. Was expected: setdate yyyy mm dd\n\n");
    return;
  }

  if (argc > 6) {
    usb_printf("\n\nToo many arguments. Was expected: yyyy mm dd [hh] [mm] [ss]\n\n");
    return;
  }

  char
    *arg1, *arg2, *arg3,
    *arg4 = NULL, *arg5 = NULL, *arg6 = NULL;

  switch (argc) {
    case 6:
      arg6 = argc_max_vec[5];
    case 5:
      arg5 = argc_max_vec[4];
    case 4:
      arg4 = argc_max_vec[3];
    default:
      arg3 = argc_max_vec[2];
      arg2 = argc_max_vec[1];
      arg1 = argc_max_vec[0];
  }

  long int yyyy, month, dd, hh, min, ss;

  if (has_longint_error(&yyyy, arg1, "yyyy"))
    return;

  if (has_longint_error(&month, arg2, "mm"))
    return;

  if (has_longint_error(&dd, arg3, "dd"))
    return;

  if (arg4 == NULL)
    hh = 0;
  else if (has_longint_error(&hh, arg4, "hh"))
    return;

  if (arg5 == NULL)
    min = 0;
  else if (has_longint_error(&min, arg5, "mm"))
    return;

  if (arg6 == NULL)
    ss = 0;
  else if (has_longint_error(&ss, arg6, "ss"))
    return;

  if ((yyyy < 0) || (yyyy > 65535) || (month < 0) || (month > 255) || (dd < 0) || (dd > 255) ||
     (hh < 0) || (hh > 255) || (min < 0) || (min > 255) || (ss < 0) || (ss > 255)) {
    usb_printf("\n\nCalendar: Number(s) out of range\n\n");
    return;
  }

  SOLAR48_DATE sd;

  sd.year   = (uint16_t)yyyy;
  sd.month  = (uint8_t)month;
  sd.day    = (uint8_t)dd;
  sd.hour   = (uint8_t)hh;
  sd.minute = (uint8_t)min;
  sd.second = (uint8_t)ss;

  if (set_date(&sd))
    print_date(&sd, NULL);
  else
    usb_printf("\n\nInvalid DATE/TIME\n\n");

CMD_END

#define HELP_USAGE01 \
    "\n\n=== SOLAR48 USAGE ===\n\n"\
    "cpuinfo                            -> information about microcontroller\n"\
    "getdate [timestamp]                -> reads current Solar48 system time or date from parsed timestamp in seconds\n"

_Static_assert(sizeof(HELP_USAGE01) < APP_TX_DATA_SIZE, "HELP_USAGE01 Help too long");

#define HELP_USAGE02 \
    "help                               -> shows this help\n"\
    "meminfo                            -> reads Solar48 system memory\n"\
    "milliseconds                       -> returns current system in milliseconds\n"

_Static_assert(sizeof(HELP_USAGE02) < APP_TX_DATA_SIZE, "HELP_USAGE02 Help too long");

#define HELP_USAGE03 \
    "ping                               -> test connection between host and Solar48\n"\
    "sensors                            -> reads sensors\n" \
    "setdate yyyy mm dd [hh] [mm] [ss]  -> sets Solar48 system data. E.g: 'setdate 2025 01 01 15 20 00'\n"

_Static_assert(sizeof(HELP_USAGE03) < APP_TX_DATA_SIZE, "HELP_USAGE03 Help too long");

#define HELP_USAGE04    "timestamp                          -> returns current system timestamp in seconds\n"

_Static_assert(sizeof(HELP_USAGE04) < APP_TX_DATA_SIZE, "HELP_USAGE04 Help too long");

#ifdef WITH_EPEVER_IP_2000
#define HELP_USAGE05    "readep2000                         -> Reads EPEVER 2000 inputs/outputs\n"

_Static_assert(sizeof(HELP_USAGE05) < APP_TX_DATA_SIZE, "HELP_USAGE05 Help too long");

#define HELP_USAGE05_1    "readep2000_status                  -> Reads EPEVER 2000 status\n"

_Static_assert(sizeof(HELP_USAGE05_1) < APP_TX_DATA_SIZE, "HELP_USAGE05_1 Help too long");

#define HELP_USAGE05_2    "readep2000_ovr_temp                -> Reads EPEVER 2000 over temperature status\n"

_Static_assert(sizeof(HELP_USAGE05_2) < APP_TX_DATA_SIZE, "HELP_USAGE05_2 Help too long");

#define HELP_USAGE05_3    "ctf_ep2000 [r|w0|w1]               -> Read|Write Clear the Faults coil.\n"

_Static_assert(sizeof(HELP_USAGE05_3) < APP_TX_DATA_SIZE, "HELP_USAGE05_3 Help too long");

#define  WITH_EPEVER_IP_2000_COUNT 4

#else
 #define  WITH_EPEVER_IP_2000_COUNT 0
#endif

#define HELP_USAGE06    "error N                            -> returns error details from code.\n"
_Static_assert(sizeof(HELP_USAGE06) < APP_TX_DATA_SIZE, "HELP_USAGE06 Help too long");

#ifdef EPEVER_TRACER6415AN

#define HELP_USAGE07    "\nrd_tr6415_rated_datum              -> Read TRACER 6415AN rated datum.\n"
_Static_assert(sizeof(HELP_USAGE07) < APP_TX_DATA_SIZE, "HELP_USAGE07 Help too long");

#define HELP_USAGE07_1    "\nrd_tr6415_real_time                -> Read TRACER 6415AN real time.\n"
_Static_assert(sizeof(HELP_USAGE07_1) < APP_TX_DATA_SIZE, "HELP_USAGE07_1 Help too long");

#define HELP_USAGE07_2    "\nrd_tr6415_real_time_status         -> Read TRACER 6415AN real time status.\n"
_Static_assert(sizeof(HELP_USAGE07_2) < APP_TX_DATA_SIZE, "HELP_USAGE07_2 Help too long");

#define HELP_USAGE07_3    "\nrd_tr6415_stat_param               -> Read TRACER 6415AN statatistical param.\n"
_Static_assert(sizeof(HELP_USAGE07_3) < APP_TX_DATA_SIZE, "HELP_USAGE07_3 Help too long");

#define HELP_USAGE07_4    "\nrd_tr6415_setting_param            -> Read TRACER 6415AN setting params.\n"
_Static_assert(sizeof(HELP_USAGE07_4) < APP_TX_DATA_SIZE, "HELP_USAGE07_4 Help too long");

#define HELP_USAGE07_5    "\nrd_tr6415_switch_values            -> Read TRACER 6415AN read switch values.\n"
_Static_assert(sizeof(HELP_USAGE07_5) < APP_TX_DATA_SIZE, "HELP_USAGE07_5 Help too long");

 #define EPEVER_TRACER6415AN_COUNT 6
#else
 #define EPEVER_TRACER6415AN_COUNT 0
#endif

CMD_BEGIN_NOARG(help)

  const char *help_usage[] = {
    HELP_USAGE01, HELP_USAGE02, HELP_USAGE03, HELP_USAGE04,
#ifdef WITH_EPEVER_IP_2000
    HELP_USAGE05, HELP_USAGE05_1, HELP_USAGE05_2, HELP_USAGE05_3,
#endif
    HELP_USAGE06,
#ifdef EPEVER_TRACER6415AN
    HELP_USAGE07, HELP_USAGE07_1, HELP_USAGE07_2, HELP_USAGE07_3, HELP_USAGE07_4, HELP_USAGE07_5,
#endif
    NULL};
  size_t help_usage_len[] = {
    sizeof(HELP_USAGE01) - 1, sizeof(HELP_USAGE02) - 1, sizeof(HELP_USAGE03) - 1, sizeof(HELP_USAGE04) - 1,
#ifdef WITH_EPEVER_IP_2000
    sizeof(HELP_USAGE05) - 1, sizeof(HELP_USAGE05_1) - 1,
    sizeof(HELP_USAGE05_2) - 1, sizeof(HELP_USAGE05_3) - 1,
#endif

    sizeof(HELP_USAGE06) - 1,

#ifdef EPEVER_TRACER6415AN
    sizeof(HELP_USAGE07) - 1, sizeof(HELP_USAGE07_1) - 1, sizeof(HELP_USAGE07_2) - 1, sizeof(HELP_USAGE07_3) - 1, sizeof(HELP_USAGE07_4) - 1, sizeof(HELP_USAGE07_5) - 1
#endif
  };

_Static_assert(((sizeof(help_usage)/sizeof(const char *)) - 1) == (5 + WITH_EPEVER_IP_2000_COUNT + EPEVER_TRACER6415AN_COUNT), "print_help error parameters");
  usb_send_chunk((uint8_t **)help_usage, help_usage_len);

CMD_END

CMD_BEGIN_NOARG(sensors)
  float temp_sensor = read_internal_temp_sensor();
  float vref = read_vref();
  usb_printf(
    "\n\nTemp (°C)    : %.2f\n"\
    "Vref (V)     : %.2f\n",
  temp_sensor, vref);
CMD_END

CMD_BEGIN_NOARG(milliseconds)
  char u64val[MIN_U64TOA_SIZE];
  usb_printf("\nMilliseconds = %s\n", u64toa(u64val, sizeof(u64val), milliseconds()));
CMD_END

CMD_BEGIN_ARG(getdate)
  uint32_t timestamp, *tm = NULL;
  long int t;

  SOLAR48_DATE sd;

  if (argc == 1) {
    char *arg1 = argc_max_vec[0];

    if (has_longint_error(&t, arg1, "[timestamp]"))
      return;

    if (valid_timestamp((int64_t)t)) {
      timestamp = (uint32_t)t;
      tm = &timestamp;
    } else {
      usb_printf("\n\nInvalid timestamp range. Valid values 0 .. 2147483647\n\n");
      return;
    }

  } else if (argc) {
    usb_printf("\n\nToo many arguments: %d. Was expected 1\n\n", (int)argc);
    return;
  }

  print_date(&sd, tm);

CMD_END

CMD_BEGIN_NOARG(timestamp)
  usb_printf("\nTIMESTAMP: %u\n", rtc_get_timestamp());
CMD_END

CMD_BEGIN_NOARG(meminfo)
  usb_print_memory_info();
CMD_END

CMD_BEGIN_NOARG(ping)
  usb_printf("\npong\n");
CMD_END

CMD_BEGIN_NOARG(cpuinfo)
  CPU cpuinfo;
  cpu_info(&cpuinfo);
  usb_printf(
    "\n\nCPU:\n===\n\n"\
    "CPUID          : %04X - %04X - %08X - %08X\n"\
    "FLASH SIZE (KB): %d\n",
    cpuinfo.cpu_uid0, cpuinfo.cpu_uid1, cpuinfo.cpu_uid2, cpuinfo.cpu_uid3,
    cpuinfo.flash_size
  );
CMD_END

#ifdef WITH_EPEVER_IP_2000

static void _readep2000_callback(int *err, EP_IP2000 *values)
{
  (void)values;
  if (*err == 0) {
    char buffer[128];
    int len;
    char *p = ep2000_as_json(buffer, sizeof(buffer), &len);
    usb_printf("%.*s", len, p);
  } else
    usb_printf("_readep2000_callback error %d\n", *err);
}

CMD_BEGIN_NOARG(readep2000)

  int err = read_ep2000(_readep2000_callback, EPEVER_IP2000_TIMEOUT);

  if (err == 0)
    usb_printf("Reading EPEVER 2000 ...\n");
  else
    usb_printf("read_ep2000 error %d\n", err);

CMD_END

static void _read_ep2000_status_callback(int *err, uint16_t *status)
{
  (void)status;
  if (*err == 0) {
    char buffer[128];
    int len;
    char *p = ep2000_status_as_json(buffer, sizeof(buffer), &len);
    usb_printf("%.*s", len, p);
  } else
    usb_printf("_read_ep2000_status_callback error %d\n", *err);
}

CMD_BEGIN_NOARG(readep2000_status)

  int err = read_ep2000_status(_read_ep2000_status_callback, EPEVER_IP2000_TIMEOUT);

  if (err == 0)
    usb_printf("Reading EPEVER 2000 status ...\n");
  else
    usb_printf("read_ep2000_status error %d\n", err);

CMD_END

static void _read_ep2000_ovr_temp_callback(int *err, uint16_t *status)
{
  (void)status;
  if (*err == 0) {
    char buffer[48];
    int len;
    char *p = read_ep2000_over_temperature_as_json(buffer, sizeof(buffer), &len);
    usb_printf("%.*s", len, p);
  } else
    usb_printf("_read_ep2000_ovr_temp_callback error %d\n", *err);
}

CMD_BEGIN_NOARG(readep2000_ovr_temp)

  int err = read_ep2000_over_temperature(_read_ep2000_ovr_temp_callback, EPEVER_IP2000_TIMEOUT);

  if (err == 0)
    usb_printf("Reading EPEVER 2000 over temperature ...\n");
  else
    usb_printf("read_ep2000_over_temperature error %d\n", err);

CMD_END

static void _read_write_ctf_ep2000_callback(int *err, uint16_t *value)
{
    if (*err == 0)
      usb_printf("Result: %s\n", (int)(*value)?"1":"0");
    else
      usb_printf("_read_write_ctf_ep2000_callback error %d\n", *err);
}

CMD_BEGIN_ARG(ctf_ep2000)

  if (argc == 1) {

    int err;
    const char *msg;

    if ARG_COMPARE("r", 0) {
      err = read_ep2000_clear_faults(_read_write_ctf_ep2000_callback, EPEVER_IP2000_TIMEOUT);
      if (err == 0)
        msg = "Reading EPEVER 2000 Clear the faults coil status ...\n";
      else {
        msg = "read_ep2000_clear_faults error %d\n";
        goto ctf_ep2000_cmd_error;
      }
    } else if ARG_COMPARE("w0", 0) {
      err = write_ep2000_clear_faults(COIL_OFF, _read_write_ctf_ep2000_callback, EPEVER_IP2000_TIMEOUT);
      if (err == 0)
        msg = "Writting OFF on EPEVER 2000 Clear the faults coil ...\n";
      else {
        msg = "write_ep2000_clear_faults(OFF) error %d\n";
        goto ctf_ep2000_cmd_error;
      }
    } else if ARG_COMPARE("w1", 0) {
      err = write_ep2000_clear_faults(COIL_ON, _read_write_ctf_ep2000_callback, EPEVER_IP2000_TIMEOUT);

      if (err == 0)
        msg = "Writting ON on EPEVER 2000 Clear the faults coil ...\n";
      else {

        msg = "write_ep2000_clear_faults(ON) error %d\n";
ctf_ep2000_cmd_error:

        usb_printf(msg, err);

        return;
      }
    } else {
      usb_printf("ctf_ep2000 error. Invalid argument \"%s\"\n", argc_max_vec[0]);
      return;
    }

    // ON SUCCESS
    usb_printf(msg);

    return;
  }

  if (argc > 1)
    usb_printf("ctf_ep2000. Too many arguments %d\n", (int)argc);
  else
    usb_printf("ctf_ep2000. Missing argument\n");

CMD_END

#endif


#ifdef EPEVER_TRACER6415AN

static void _rd_tr6415_rated_datum_callback(int *err, EP_TRACER6415AN_RATED_DATUM *data)
{
  (void)data;
  if (*err == 0) {
    char buf[128];
    usb_printf("%s", rs485_epever_tracer6415an_read_rated_datum_as_json(buf, sizeof(buf), NULL));
  } else
    usb_printf("_rd_tr6415_rated_datum_callback error %d\n", *err);
}

CMD_BEGIN_NOARG(rd_tr6415_rated_datum)

  int err = rs485_epever_tracer6415an_read_rated_datum(_rd_tr6415_rated_datum_callback, EPEVER_TRACER6415AN_TIMEOUT);

  if (err == 0)
    usb_printf("Reading TRACER 6415AN rated datum ...\n");
  else
    usb_printf("rs485_epever_tracer6415an_read_rated_datum error %d\n", err);

CMD_END

static void _rd_tr6415_real_time_callback(int *err, EP_TRACER6415AN_REAL_TIME_DATA *data)
{
  (void)data;

  if (*err == 0) {
    char buf[128];
    usb_printf("%s", rs485_epever_tracer6415an_real_time_data_as_json(buf, sizeof(buf), NULL));
  } else
    usb_printf("_rd_tr6415_real_time_callback error %d\n", *err);
}

CMD_BEGIN_NOARG(rd_tr6415_real_time)

  int err = rs485_epever_tracer6415an_real_time_data(_rd_tr6415_real_time_callback, EPEVER_TRACER6415AN_TIMEOUT);

  if (err == 0)
    usb_printf("Reading TRACER 6415AN real time ...\n");
  else
    usb_printf("rs485_epever_tracer6415an_real_time_data_receive error %d\n", err);

CMD_END

static void _rd_tr6415_real_time_status_callback(int *err, EP_TRACER6415AN_REAL_TIME_STATUS *real_time_status)
{
  (void)real_time_status;
  if (*err == 0) {
    char buf[512];
    usb_printf("%s", rs485_epever_tracer6415an_real_time_status_as_json(buf, sizeof(buf), NULL));
  } else
    usb_printf("_rd_tr6415_real_time_status_callback error %d\n", *err);
}

CMD_BEGIN_NOARG(rd_tr6415_real_time_status)

  int err = rs485_epever_tracer6415an_real_time_status(_rd_tr6415_real_time_status_callback, EPEVER_TRACER6415AN_TIMEOUT);

  if (err == 0)
    usb_printf("Reading TRACER 6415AN real time status ...\n");
  else
    usb_printf("rs485_epever_tracer6415an_real_time_data_receive error %d\n", err);

CMD_END

static void _rd_tr6415_statistical_parameters_callback(int *err, EP_TRACER6415AN_STATISTICAL_PARAMETERS *data)
{
  (void)data;

  if (*err == 0) {
    char buf[256];
    usb_printf("%s", rs485_epever_tracer6415an_statistical_parameters_as_json(buf, sizeof(buf), NULL));
  } else
    usb_printf("_rd_tr6415_statistical_parameters_callback error %d\n", *err);

}

CMD_BEGIN_NOARG(rd_tr6415_stat_param)

  int err = rs485_epever_tracer6415an_statistical_parameters(_rd_tr6415_statistical_parameters_callback, EPEVER_TRACER6415AN_TIMEOUT);

  if (err == 0)
    usb_printf("Reading TRACER 6415AN statistical parameters ...\n");
  else
    usb_printf("rs485_epever_tracer6415an_statistical_parameters error %d\n", err);

CMD_END

static void _rd_tr6415_setting_parameters_callback(int *err, EP_TRACER6415AN_SETTING_PARAMETERS *data)
{
  (void)data;

  if (*err == 0) {
    char buf[256];
    usb_printf("%s", rs485_epever_tracer6415an_setting_parameters_as_json(buf, sizeof(buf), NULL));
  } else
    usb_printf("_rd_tr6415_setting_parameters_callback error %d\n", *err);

}

CMD_BEGIN_NOARG(rd_tr6415_setting_param)

  int err = rs485_epever_tracer6415an_setting_parameters(_rd_tr6415_setting_parameters_callback, EPEVER_TRACER6415AN_TIMEOUT);

  if (err == 0)
    usb_printf("Reading TRACER 6415AN setting parameters ...\n");
  else
    usb_printf("rs485_epever_tracer6415an_setting_parameters error %d\n", err);

CMD_END

static void _rd_tr6415_rd_switch_values_callback(int *err, EP_TRACER6415AN_SWITCH_VALUES *data)
{
  (void)data;

  if (*err == 0) {
    char buf[256];
    usb_printf("%s", rs485_epever_tracer6415an_rd_switch_values_as_json(buf, sizeof(buf), NULL));
  } else
    usb_printf("_rd_tr6415_rd_switch_values_callback error %d\n", *err);

}

CMD_BEGIN_NOARG(rd_tr6415_switch_values)

  int err = rs485_epever_tracer6415an_rd_switch_values(_rd_tr6415_rd_switch_values_callback, EPEVER_TRACER6415AN_TIMEOUT);

  if (err == 0)
    usb_printf("Reading TRACER 6415AN switch values ...\n");
  else
    usb_printf("rs485_epever_tracer6415an_rd_switch_values error %d\n", err);

CMD_END

#endif

CMD_BEGIN_ARG(error)

  if (argc == 1) {
    long int n;
    if (has_longint_error(&n, argc_max_vec[0], "N") == 0)
      usb_printf("%s\n", error_name((int)n));
  } else if (argc)
    usb_printf("error list error. Too many arguments %d\n", (int)argc);
  else
    usb_printf("error list error. Missing argument\n");

CMD_END

static uint16_t build_argc(char *argument)
{
  char *p = argument, *r, **argc_vec;
  uint16_t argc = 0;

  argument_buffer[0] = 0;

  while ((*p == ' ') && (*p != 0))
    ++p;

  if (*p == 0)
    return 0;

  strncpy(argument_buffer, p, ARGUMENT_BUFFER_MAX_SIZE);
  memset((void *)argc_max_vec, 0, ARG_MAX_VEC_SZ*sizeof(char *));
  argument_buffer[ARGUMENT_BUFFER_MAX_SIZE -1] = 0;

  p = argument_buffer;
  while ((*p != 0) && (*p != ' '))
    p++;

  if (*p == 0)
    return 0;

  *p = 0;

  while (*(++p) == ' ');

  r = p;

  if ((++r) >= &MAX_BUF_END)
    return 0;

  // Special case ex.: "command a" where arg is 1 and has one char
  if (*r == 0) {
    argc_max_vec[0] = p;
    return 1;
  }

  argc_vec = argc_max_vec;

  while (*r != 0) {
    while ((*r != ' ') && (*r != 0)) {
      if (++r >= &MAX_BUF_END)
        break;
    }

    *argc_vec = p;
    *r = 0;

    while (*(++r) == ' ');

    if (r >= &MAX_BUF_END)
      return argc;

    p = r;
    ++argc;

    if ((++argc_vec) > &MAX_VEC_END)
      break;
  }

  return argc;
}
