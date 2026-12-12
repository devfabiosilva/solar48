#include <stdbool.h>
#include <rs485.h>
#include <system.h>
#include <time.h>
#include <drivers/communication/epever_tracer6415an.h>
#include <drivers/communication/epever_tracer6415an_macros.h>
#include <string.h>
#include <errors.h>
#include <types.h>
#include <stdio.h>

static EP_TRACER6415AN_RATED_DATUM epever_tracer6415an_rated_datum_record = {0};
static volatile bool epever_tracer6415an_lock = false;
static int epever_tracer6415an_err = 0;
static epever_tracer6415an_read_rated_datum_cb tracer6415an_read_rated_datum_cb = NULL;

#define TRACER6415AN_COPY_AND_FINISH(parent, dest) \
  memcpy((void *)&parent.dest, (void *)data, sizeof(parent.dest));

#define TRACER6415AN_COPY_AND_ADVANCE_N(parent, dest, n) \
  TRACER6415AN_COPY_AND_FINISH(parent, dest) \
  data += n;

#define TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE(dest) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_rated_datum_record, dest, sizeof(epever_tracer6415an_rated_datum_record.dest))

#define TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE_U16(dest, n) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_rated_datum_record, dest, (sizeof(uint16_t)*(n)))

#define TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE_FINISH(dest) \
  TRACER6415AN_COPY_AND_FINISH(epever_tracer6415an_rated_datum_record, dest)

static void rs485_epever_tracer6415an_read_rated_datum_receive(int status, MB_FUNCTION function, uint8_t *data, uint16_t data_size)
{
  (void)function;

  if ((epever_tracer6415an_err = status) == MASTER_TRANSFER_SUCCESS) {
      if (EP_TRACER6415AN_RATED_DATUM_ELEMENTS == data_size) { // Is redundant. ModBus checker guarantees that element has same size

        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE(array_rated_votage)
        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE(array_rated_current)
        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE(array_rated_power)
        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE(battery_rated_voltage)
        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE(battery_rated_current)
        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE(battery_rated_power)
        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE_U16(charging_mode, 0x300E - 0x3008)
        TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE_FINISH(rated_current_load)

        epever_tracer6415an_err = 0; // Success
      } else
        epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_ELEM_NOT_MATCH;
  }

  if (tracer6415an_read_rated_datum_cb)
    tracer6415an_read_rated_datum_cb(&epever_tracer6415an_err, &epever_tracer6415an_rated_datum_record);
  else 
    error_handler(E_EPEVER_TRACER_6415AN_ILLEGAL_CALLBACK_RATED_DATUM);

  tracer6415an_read_rated_datum_cb = NULL;
  sys_unlock(&epever_tracer6415an_lock);
}

#undef TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE
#undef TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE_U16
#undef TRACER6415AN_RATED_DATUM_COPY_AND_ADVANCE_FINISH

int rs485_epever_tracer6415an_read_rated_datum(epever_tracer6415an_read_rated_datum_cb callback, uint32_t wait_unlock_timeout)
{
  TIMEOUT_MS timeout_ms;

  tracer6415an_read_rated_datum_cb = NULL;
  if (sys_try_lock(&epever_tracer6415an_lock, &timeout_ms, wait_unlock_timeout, NULL)) {

    tracer6415an_read_rated_datum_cb = callback;
    epever_tracer6415an_err = MASTER_READ_INPUT_REGISTERS(EPEVER_TRACER6414AN_SLAVE_ADDRESS, RATED_DATUM_INITIAL_ADDRESS, EP_TRACER6415AN_RATED_DATUM_ELEMENTS, EPEVER_TRACER6414AN_TIMEOUT, rs485_epever_tracer6415an_read_rated_datum_receive); 

    if (epever_tracer6415an_err) {
      tracer6415an_read_rated_datum_cb = NULL;
      sys_unlock(&epever_tracer6415an_lock);
    }

  } else
    epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_READ_RATED_DATUM_BUSY;

  return epever_tracer6415an_err;
}
#define REAL_FROM_U32(parent, buf, prec) \
  real_u32_prec(buf, sizeof(buf), NULL, (uint32_t)parent.buf, prec)

FUNC_AS_JSON(
  rs485_epever_tracer6415an_read_rated_datum,
  char array_rated_votage[REAL_FROM_U32_TRACER6415AN_PREC];
  char array_rated_current[REAL_FROM_U32_TRACER6415AN_PREC];
  char array_rated_power[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_rated_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_rated_current[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_rated_power[REAL_FROM_U32_TRACER6415AN_PREC];
  char rated_current_load[REAL_FROM_U32_TRACER6415AN_PREC];
  char *charging_mode;

  switch (epever_tracer6415an_rated_datum_record.charging_mode) {
    case 0:
      charging_mode = "Connect/disconnect";
      break;
    case 1:
      charging_mode = "PWM";
      break;
    case 2:
      charging_mode = "MPPT";
      break;
    default:
      charging_mode = "Unknown status";
  }
  ,
  E_EPEVER_TRACER_6415AN_RATED_DATUM,
  "{"
  "  \"ArrayRatedVotage\": %s,"
  "  \"ArrayRatedCurrent\": %s,"
  "  \"ArrayRatedPower\": %s,"
  "  \"BatteryRatedVoltage\": %s,"
  "  \"BatteryRatedCurrent\": %s,"
  "  \"BatteryRatedPower\": %s,"
  "  \"CharginMode\": %s,"
  "  \"RatedCurrentOfLoad\": %s"
  "}",
  REAL_FROM_U32(epever_tracer6415an_rated_datum_record, array_rated_votage, 100),
  REAL_FROM_U32(epever_tracer6415an_rated_datum_record, array_rated_current, 100),
  REAL_FROM_U32(epever_tracer6415an_rated_datum_record, array_rated_power, 100),
  REAL_FROM_U32(epever_tracer6415an_rated_datum_record, battery_rated_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_rated_datum_record, battery_rated_current, 100),
  REAL_FROM_U32(epever_tracer6415an_rated_datum_record, battery_rated_power, 100),
  charging_mode,
  REAL_FROM_U32(epever_tracer6415an_rated_datum_record, rated_current_load, 100)
)

#define TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(dest) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_real_time_data_record, dest, sizeof(epever_tracer6415an_real_time_data_record.dest))

#define TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE_U16(dest, n) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_real_time_data_record, dest, (sizeof(uint16_t)*(n)))

#define TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE_FINISH(dest) \
  TRACER6415AN_COPY_AND_FINISH(epever_tracer6415an_real_time_data_record, dest)

static EP_TRACER6415AN_REAL_TIME_DATA epever_tracer6415an_real_time_data_record = {0};
static epever_tracer6415an_real_time_data_cb tracer6415an_real_time_data_cb = NULL;

static void rs485_epever_tracer6415an_real_time_data_receive(int status, MB_FUNCTION function, uint8_t *data, uint16_t data_size)
{
  (void)function;

  if ((epever_tracer6415an_err = status) == MASTER_TRANSFER_SUCCESS) {
      if (EP_TRACER6415AN_REAL_TIME_DATA_ELEMENTS == data_size) { // Is redundant. ModBus checker guarantees that element has same size

        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(pv_array_input_voltage)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(pv_array_input_current)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE_U16(pv_array_input_power, 0x3106 - 0x3103)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE_U16(battery_power, 0x310C - 0x3107)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(load_voltage)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(load_current)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(load_power)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(battery_temperature)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE_U16(temperature_inside_equipament, 0x311A - 0x3111)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE(battery_soc)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE_U16(remote_battery_temperature, 0x311D - 0x311B)
        TRACER6415AN_REAL_TIME_DATA_COPY_AND_ADVANCE_FINISH(battery_real_rated_power)

        epever_tracer6415an_err = 0; // Success
      } else
        epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_REAL_TIME_ELEM_NOT_MATCH;
  }

  if (tracer6415an_real_time_data_cb)
    tracer6415an_real_time_data_cb(&epever_tracer6415an_err, &epever_tracer6415an_real_time_data_record);
  else
    error_handler(E_EPEVER_TRACER_6415AN_ILLEGAL_CALLBACK_REAL_TIME);

  tracer6415an_real_time_data_cb = NULL;
  sys_unlock(&epever_tracer6415an_lock);
}

int rs485_epever_tracer6415an_real_time_data(epever_tracer6415an_real_time_data_cb callback, uint32_t wait_unlock_timeout)
{
  TIMEOUT_MS timeout_ms;

  tracer6415an_real_time_data_cb = NULL;
  if (sys_try_lock(&epever_tracer6415an_lock, &timeout_ms, wait_unlock_timeout, NULL)) {

    tracer6415an_real_time_data_cb = callback;
    epever_tracer6415an_err = MASTER_READ_INPUT_REGISTERS(EPEVER_TRACER6414AN_SLAVE_ADDRESS, EP_TRACER6415AN_REAL_TIME_DATA_INITIAL_ADDRESS, EP_TRACER6415AN_REAL_TIME_DATA_ELEMENTS, EPEVER_TRACER6414AN_TIMEOUT, rs485_epever_tracer6415an_real_time_data_receive); 

    if (epever_tracer6415an_err) {
      tracer6415an_real_time_data_cb = NULL;
      sys_unlock(&epever_tracer6415an_lock);
    }

  } else
    epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_REAL_TIME_DATA_BUSY;

  return epever_tracer6415an_err;
}

FUNC_AS_JSON(
  rs485_epever_tracer6415an_real_time_data,
  char pv_array_input_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char pv_array_input_current[REAL_FROM_U32_TRACER6415AN_PREC];
  char pv_array_input_power[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_power[REAL_FROM_U32_TRACER6415AN_PREC];
  char load_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char load_current[REAL_FROM_U32_TRACER6415AN_PREC];
  char load_power[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_temperature[REAL_FROM_U32_TRACER6415AN_PREC];
  char temperature_inside_equipament[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_soc[REAL_FROM_U32_TRACER6415AN_PREC];
  char remote_battery_temperature[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_real_rated_power[REAL_FROM_U32_TRACER6415AN_PREC];
  ,
  E_EPEVER_TRACER_6415AN_REAL_TIME,
  "{"
  "  \"PVArrayInputVoltage\": %s,"
  "  \"PVArrayInputCurrent\": %s,"
  "  \"PVArrayInputPower\": %s,"
  "  \"BatteryPower\": %s,"
  "  \"LoadVoltage\": %s,"
  "  \"LoadCurrent\": %s,"
  "  \"LoadPower\": %s,"
  "  \"BatteryTemperature\": %s,"
  "  \"TemperatureInsideEquipament\": %s,"
  "  \"BatterySoc\": %s,"
  "  \"RemoteBatteryTemperature\": %s,"
  "  \"BatteryRealRatedPower\": %s"
  "}",
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, pv_array_input_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, pv_array_input_current, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, pv_array_input_power, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, battery_power, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, load_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, load_current, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, load_power, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, battery_temperature, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, temperature_inside_equipament, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, battery_soc, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, remote_battery_temperature, 100),
  REAL_FROM_U32(epever_tracer6415an_real_time_data_record, battery_real_rated_power, 100)
)

static EP_TRACER6415AN_REAL_TIME_STATUS epever_tracer6415an_real_time_status_record = {0};
static epever_tracer6415an_real_time_status_cb tracer6415an_real_time_status_cb = NULL;

#define TRACER6415AN_REAL_TIME_STATUS_COPY_AND_ADVANCE(dest) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_real_time_status_record, dest, sizeof(epever_tracer6415an_real_time_status_record.dest))

#define TRACER6415AN_REAL_TIME_STATUS_COPY_AND_ADVANCE_U16(dest, n) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_real_time_status_record, dest, (sizeof(uint16_t)*(n)))

#define TRACER6415AN_REAL_TIME_STATUS_COPY_AND_ADVANCE_FINISH(dest) \
  TRACER6415AN_COPY_AND_FINISH(epever_tracer6415an_real_time_status_record, dest)

static void rs485_epever_tracer6415an_real_time_status_receive(int status, MB_FUNCTION function, uint8_t *data, uint16_t data_size)
{
  (void)function;

  if ((epever_tracer6415an_err = status) == MASTER_TRANSFER_SUCCESS) {
      if (EP_TRACER6415AN_REAL_TIME_STATUS_ELEMENTS == data_size) { // Is redundant. ModBus checker guarantees that element has same size

        TRACER6415AN_REAL_TIME_STATUS_COPY_AND_ADVANCE(battery_status)
        TRACER6415AN_REAL_TIME_STATUS_COPY_AND_ADVANCE(charging_equipment_status)
        TRACER6415AN_REAL_TIME_STATUS_COPY_AND_ADVANCE_FINISH(discharging_equipment_status)

        epever_tracer6415an_err = 0; // Success
      } else
        epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_REAL_TIME_STATUS_ELEM_NOT_MATCH;
  }

  if (tracer6415an_real_time_status_cb)
    tracer6415an_real_time_status_cb(&epever_tracer6415an_err, &epever_tracer6415an_real_time_status_record);
  else
    error_handler(E_EPEVER_TRACER_6415AN_ILLEGAL_CALLBACK_REAL_TIME_STATUS);

  tracer6415an_real_time_status_cb = NULL;
  sys_unlock(&epever_tracer6415an_lock);
}

int rs485_epever_tracer6415an_real_time_status(epever_tracer6415an_real_time_status_cb callback, uint32_t wait_unlock_timeout)
{
  TIMEOUT_MS timeout_ms;

  tracer6415an_real_time_status_cb = NULL;
  if (sys_try_lock(&epever_tracer6415an_lock, &timeout_ms, wait_unlock_timeout, NULL)) {

    tracer6415an_real_time_status_cb = callback;
    epever_tracer6415an_err = MASTER_READ_INPUT_REGISTERS(EPEVER_TRACER6414AN_SLAVE_ADDRESS, EP_TRACER6415AN_REAL_TIME_STATUS_INITIAL_ADDRESS, EP_TRACER6415AN_REAL_TIME_STATUS_ELEMENTS, EPEVER_TRACER6414AN_TIMEOUT, rs485_epever_tracer6415an_real_time_status_receive); 

    if (epever_tracer6415an_err) {
      tracer6415an_real_time_status_cb = NULL;
      sys_unlock(&epever_tracer6415an_lock);
    }

  } else
    epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_REAL_TIME_STATUS_BUSY;

  return epever_tracer6415an_err;
}

FUNC_AS_JSON(
  rs485_epever_tracer6415an_real_time_status,
  char *battery_voltage;
  char *battery_temp;

  switch (epever_tracer6415an_real_time_status_record.battery_status & 0x07) {
    case 0:
      battery_voltage = NORMAL;
      break;
    case 1:
      battery_voltage = "Overvolt";
      break;
    case 2:
      battery_voltage = "Under volt";
      break;
    case 3:
      battery_voltage = "Low Volt Disconnect";
      break;
    case 4:
      battery_voltage = "Fault";
      break;
    default:
      battery_voltage = UNKNOWN_STATUS;
  }

  switch (epever_tracer6415an_real_time_status_record.battery_status & ((0x07)>>4)) {
    case 0:
      battery_temp = NORMAL;
      break;
    case 1:
      battery_temp = "Over temp. (Higher than the warning settings)";
      break;
    case 2:
      battery_temp = "Low temp. (Lower than the warning settings)";
      break;
    default:
      battery_temp = UNKNOWN_STATUS;
  }

  DECL_STR_ARR(charg_eq_input_volt, NORMAL, "No power connected", "Higher volt input", "Input volt error")

  DECL_STR_ARR(charging_status, "No charging", "Float", "Boost", "Equalization")

  DECL_STR_ARR(charging_equip__input_volt, NORMAL, "Low", "High", "No access")

  DECL_STR_ARR(charging_equip__output_power, "Light load", "Moderate", "Rated", "Overload")

  ,
  E_EPEVER_TRACER_6415AN_REAL_TIME_STATUS
  ,
  "{"
  "  \"Battery\": {"
  "    \"Voltage\": %s,"
  "    \"Temp\": %s,"
  "    \"InnerResistence\": %s,"
  "    \"IsWrongRatedVoltage\": %s"
  "  },"
  "  \"ChargingEquipment\": {"
  "     \"InputVolt\": %s,"
  "     \"Charging_MOSFET_IsShort\": %s,"
  "     \"ChargingOrAntiReverse_MOSFET_IsShort\": %s,"
  "     \"AntiReverse_MOSFET_IsShort\": %s,"
  "     \"InputIsOverCurrent\": %s,"
  "     \"TheLoadIsOverCurrent\": %s,"
  "     \"TheLoadIsShort\": %s,"
  "     \"Load_MOSFET_IsShort\": %s,"
  "     \"PVInputIsShort\": %s,"
  "     \"Charging\": %s,"
  "     \"IsFault\": %s,"
  "     \"RunningMode\": %s"
  "  },"
  "  \"DischargingEquipmentStatus\": {"
  "     \"InputVolt\": %s,"
  "     \"OutputPower\": %s,"
  "     \"ShortCircuit\": %s,"
  "     \"UnableToDischarge\": %s,"
  "     \"UnableToStopDischarging\": %s,"
  "     \"OutputVoltageAbnormal\": %s,"
  "     \"InputOverPressure\": %s,"
  "     \"HighVoltageSideShortCircuit\": %s,"
  "     \"BoostOverPressure\": %s,"
  "     \"OutputOverPressure\": %s,"
  "     \"IsFault\": %s,"
  "     \"IsRunning\": %s"
  "  }"
  "}",
  battery_voltage,
  battery_temp,
  (epever_tracer6415an_real_time_status_record.battery_status & (1<<8))?ABNORMAL:NORMAL,
  (epever_tracer6415an_real_time_status_record.battery_status & (1<<15))?T:F,
  charg_eq_input_volt[(size_t)((epever_tracer6415an_real_time_status_record.charging_equipment_status>>14)&3)],
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<13))?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<12))?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<11))?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<10))?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<9))?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<8))?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<7))?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&(1<<4))?T:F,
  charging_status[(size_t)((epever_tracer6415an_real_time_status_record.charging_equipment_status>>2)&3)],
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&2)?T:F,
  (epever_tracer6415an_real_time_status_record.charging_equipment_status&1)?"Running":"StandBy",
  charging_equip__input_volt[(size_t)((epever_tracer6415an_real_time_status_record.discharging_equipment_status>>14)&3)],
  charging_equip__output_power[(size_t)((epever_tracer6415an_real_time_status_record.discharging_equipment_status>>12)&3)],
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<11))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<10))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<9))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<8))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<7))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<6))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<5))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<4))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<1))?T:F,
  (epever_tracer6415an_real_time_status_record.discharging_equipment_status&(1<<0))?T:F
)

static EP_TRACER6415AN_STATISTICAL_PARAMETERS epever_tracer6415an_statistical_parameters_record =  {0};
static epever_tracer6415an_statistical_parameters_cb tracer6415an_statistical_parameters_cb = NULL;

#define TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(dest) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_statistical_parameters_record, dest, sizeof(epever_tracer6415an_statistical_parameters_record.dest))

#define TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE_U16(dest, n) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_statistical_parameters_record, dest, (sizeof(uint16_t)*(n)))

#define TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE_FINISH(dest) \
  TRACER6415AN_COPY_AND_FINISH(epever_tracer6415an_statistical_parameters_record, dest)

static void rs485_epever_tracer6415an_statistical_parameters_receive(int status, MB_FUNCTION function, uint8_t *data, uint16_t data_size)
{
  (void)function;

  if ((epever_tracer6415an_err = status) == MASTER_TRANSFER_SUCCESS) {
      if (EP_TRACER6415AN_REAL_TIME_STATUS_ELEMENTS == data_size) { // Is redundant. ModBus checker guarantees that element has same size

        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(maximum_pv_voltage_today)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(minimum_pv_voltage_today)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(maximum_battery_voltage_today)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(minimum_battery_voltage_today)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(consumed_energy_today)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(consumed_energy_this_month)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(consumed_energy_this_year)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(total_consumed_energy)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(generated_energy_today);
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(generated_energy_this_month)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE(generated_energy_this_year)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE_U16(battery_voltage, 0x331A - 0x3313)
        TRACER6415AN_STATISTICAL_PARAMETERS_COPY_AND_ADVANCE_FINISH(battery_current)

        epever_tracer6415an_err = 0; // Success
      } else
        epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_STATISTICAL_PARAMETERS_ELEM_NOT_MATCH;
  }

  if (tracer6415an_statistical_parameters_cb)
    tracer6415an_statistical_parameters_cb(&epever_tracer6415an_err, &epever_tracer6415an_statistical_parameters_record);
  else
    error_handler(E_EPEVER_TRACER_6415AN_ILLEGAL_CALLBACK_STATISTICAL_PARAMETERS_RECEIVE);

  tracer6415an_statistical_parameters_cb = NULL;
  sys_unlock(&epever_tracer6415an_lock);
}

int rs485_epever_tracer6415an_statistical_parameters(epever_tracer6415an_statistical_parameters_cb callback, uint32_t wait_unlock_timeout)
{
  TIMEOUT_MS timeout_ms;

  tracer6415an_statistical_parameters_cb = NULL;
  if (sys_try_lock(&epever_tracer6415an_lock, &timeout_ms, wait_unlock_timeout, NULL)) {

    tracer6415an_statistical_parameters_cb = callback;
    epever_tracer6415an_err = MASTER_READ_INPUT_REGISTERS(EPEVER_TRACER6414AN_SLAVE_ADDRESS, EP_TRACER6415AN_STATISTICAL_PARAMETERS_INITIAL_ADDRESS, EP_TRACER6415AN_STATISTICAL_PARAMETERS_ELEMENTS, EPEVER_TRACER6414AN_TIMEOUT, rs485_epever_tracer6415an_statistical_parameters_receive); 

    if (epever_tracer6415an_err) {
      tracer6415an_statistical_parameters_cb = NULL;
      sys_unlock(&epever_tracer6415an_lock);
    }

  } else
    epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_STATISTICAL_PARAMETERS_BUSY;

  return epever_tracer6415an_err;
}

FUNC_AS_JSON(
  rs485_epever_tracer6415an_statistical_parameters,
  char maximum_pv_voltage_today[REAL_FROM_U32_TRACER6415AN_PREC];
  char minimum_pv_voltage_today[REAL_FROM_U32_TRACER6415AN_PREC];
  char maximum_battery_voltage_today[REAL_FROM_U32_TRACER6415AN_PREC];
  char minimum_battery_voltage_today[REAL_FROM_U32_TRACER6415AN_PREC];
  char consumed_energy_today[REAL_FROM_U32_TRACER6415AN_PREC];
  char consumed_energy_this_month[REAL_FROM_U32_TRACER6415AN_PREC];
  char consumed_energy_this_year[REAL_FROM_U32_TRACER6415AN_PREC];
  char total_consumed_energy[REAL_FROM_U32_TRACER6415AN_PREC];
  char generated_energy_today[REAL_FROM_U32_TRACER6415AN_PREC];
  char generated_energy_this_month[REAL_FROM_U32_TRACER6415AN_PREC];
  char generated_energy_this_year[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_current[REAL_FROM_U32_TRACER6415AN_PREC];
  ,
  E_EPEVER_TRACER_6415AN_STATISTICAL_PARAMETERS
  ,
  "{"
  "  \"MaximumPVVoltageToday\": %s,"
  "  \"MinimumPVVoltageToday\": %s,"
  "  \"MaximumBatteryVoltageToday\": %s,"
  "  \"MinimumBatteryVoltageToday\": %s,"
  "  \"ConsumedEnergyToday\": %s,"
  "  \"ConsumedEnergyThisMonth\": %s,"
  "  \"ConsumedEnergyThisYear\": %s,"
  "  \"TotalConsumedEnergy\": %s,"
  "  \"GeneratedEnergyToday\": %s,"
  "  \"GeneratedEnergyThisMonth\": %s,"
  "  \"GeneratedEnergyThisYear\": %s,"
  "  \"BatteryVoltage\": %s,"
  "  \"BatteryCurrent\": %s"
  "}"
  ,
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, maximum_pv_voltage_today, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, minimum_pv_voltage_today, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, maximum_battery_voltage_today, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, minimum_battery_voltage_today, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, consumed_energy_today, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, consumed_energy_this_month, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, consumed_energy_this_year, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, total_consumed_energy, 100),

  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, generated_energy_today, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, generated_energy_this_month, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, generated_energy_this_year, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, battery_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_statistical_parameters_record, battery_current, 100)
)

static EP_TRACER6415AN_SETTING_PARAMETERS epever_tracer6415an_setting_parameters_record = {0};
//
static epever_tracer6415an_setting_parameters_cb tracer6415an_setting_parameters_cb = NULL;

static epever_tracer6415an_switch_values_cb tracer6415an_switch_values_cb = NULL;

static EP_TRACER6415AN_SWITCH_VALUES epever_tracer6415an_switch_values_record = {0};

#define TRACER6415AN_SWITCH_VALUES_COPY_AND_ADVANCE(dest) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_switch_values_record, dest, sizeof(epever_tracer6415an_switch_values_record.dest))

#define TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(dest) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_setting_parameters_record, dest, sizeof(epever_tracer6415an_setting_parameters_record.dest))

#define TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_U16(dest, n) \
  TRACER6415AN_COPY_AND_ADVANCE_N(epever_tracer6415an_setting_parameters_record, dest, (sizeof(uint16_t)*(n)))

#define TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_FINISH(dest) \
  TRACER6415AN_COPY_AND_FINISH(epever_tracer6415an_setting_parameters_record, dest)

static void rs485_epever_tracer6415an_setting_parameters_receive(int status, MB_FUNCTION function, uint8_t *data, uint16_t data_size)
{
  (void)function;

  if ((epever_tracer6415an_err = status) == MASTER_TRANSFER_SUCCESS) {
      if (EP_TRACER6415AN_SETTING_PARAMETERS_ELEMENTS == data_size) { // Is redundant. ModBus checker guarantees that element has same size

        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(battery_type)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(battery_capacity)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(temperature_compensation_coeficient)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(high_volt_disconnect)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(changing_limit_voltage)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(over_voltage_reconnect)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(equalization_voltage)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(boost_voltage)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(float_voltage)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(boost_reconnect_voltage)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(low_voltage_reconnect)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(under_voltage_recover)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(under_voltage_warning)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(low_voltage_disconnect)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_U16(dischanging_limit_voltage, 0x9013 - 0x900E)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(real_time_clock_A)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(real_time_clock_B)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(real_time_clock_C)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(battery_temperature_warning_upper_limit)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(battery_temperature_warning_lower_limit)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(controller_inner_temperature_upper_limit)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(controller_inner_temperature_upper_limit_recover)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(day_time_threshold_vold)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(light_signal_startup_night_delay_time)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(light_time_threshold_volt)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_U16(light_signal_close_day_delay_time, 0x903D - 0x9021)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(load_controlling_modes)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(working_time_length_1)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_U16(working_time_length_2, 0x9042 - 0x903F)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_on_timer_1_A)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_on_timer_1_B)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_on_timer_1_C)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_off_timer_1_A)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_off_timer_1_B)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_off_timer_1_C)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_on_timer_2_A)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_on_timer_2_B)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_on_timer_2_C)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_off_timer_2_A)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(turn_off_timer_2_B)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_U16(turn_off_timer_2_C, 0x9063 - 0x904D)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_U16(backlight_time, 0x9065 - 0x9063)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(lenght_of_night)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(device_configure_of_main_power_supply)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE_U16(battery_rated_voltage_code, 0x906A - 0x9067)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(default_load_on_off_in_manual_mode)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(equalize_duration)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(boost_duration)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(discharge_percentage)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(charging_percentage)
        TRACER6415AN_SETTING_PARAMETERS_COPY_AND_ADVANCE(management_modes_of_battery_charging_and_discharging)

        epever_tracer6415an_err = 0; // Success
      } else
        epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_SETTING_PARAMETERS_ELEM_NOT_MATCH;
  }

  if (tracer6415an_setting_parameters_cb)
    tracer6415an_setting_parameters_cb(&epever_tracer6415an_err, &epever_tracer6415an_setting_parameters_record);
  else
    error_handler(E_EPEVER_TRACER_6415AN_ILLEGAL_CALLBACK_SETTING_PARAMETERS_RECEIVE);

  tracer6415an_setting_parameters_cb = NULL;
  sys_unlock(&epever_tracer6415an_lock);
}

int rs485_epever_tracer6415an_setting_parameters(epever_tracer6415an_setting_parameters_cb callback, uint32_t wait_unlock_timeout)
{
  TIMEOUT_MS timeout_ms;

  tracer6415an_setting_parameters_cb = NULL;
  if (sys_try_lock(&epever_tracer6415an_lock, &timeout_ms, wait_unlock_timeout, NULL)) {

    tracer6415an_setting_parameters_cb = callback;
    epever_tracer6415an_err = MASTER_READ_INPUT_REGISTERS(EPEVER_TRACER6414AN_SLAVE_ADDRESS, EP_TRACER6415AN_SETTING_PARAMETERS_INITIAL_ADDRESS, EP_TRACER6415AN_SETTING_PARAMETERS_ELEMENTS, EPEVER_TRACER6414AN_TIMEOUT, rs485_epever_tracer6415an_setting_parameters_receive); 

    if (epever_tracer6415an_err) {
      tracer6415an_setting_parameters_cb = NULL;
      sys_unlock(&epever_tracer6415an_lock);
    }

  } else
    epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_SETTING_PARAMETERS_BUSY;

  return epever_tracer6415an_err;
}

static const char *_rs485_epever_tracer6415an_setting_parameters_rtc(char *buf, size_t buf_sz)
{
  // Y M  | D  H  | M  S
  //26 11 | 03 13 | 54 02 = 12 chars + 1 = 13 chars
  //261103135402

  if (buf_sz > 12) {
    char *ptr = buf;

    bcd_u16(ptr, buf_sz, epever_tracer6415an_setting_parameters_record.real_time_clock_C);
    ptr += 4;
    buf_sz -= 4;

    bcd_u16(ptr, buf_sz, epever_tracer6415an_setting_parameters_record.real_time_clock_B);
    ptr += 4;
    buf_sz -= 4;

    bcd_u16(ptr, buf_sz, epever_tracer6415an_setting_parameters_record.real_time_clock_A);

  } else if (buf_sz > 1) {
    buf[0] = '?';
    buf[1] = 0;
  } else if (buf_sz) {
    buf[0] = 0;
  }

  return (const char *)buf;
}
#define _SELECT_ITEM(name, on_error) \
  return ((size_t)value < (sizeof(name)/sizeof(name[0])))?name[(size_t)value]:on_error;

static const char *_rs485_epever_tracer6415an_setting_parameters_battery_type(uint16_t value)
{
  const char *_battery_type_ls[] = {
    "User defined",
    "Sealed",
    "GEL",
    "Fooded"
  };

  _Static_assert(sizeof(_battery_type_ls)/sizeof(const char *) == 4, "_battery_type_ls must have 4 elements");

  _SELECT_ITEM(_battery_type_ls, "Unknown battery type")
}

static const char *_rs485_epever_tracer6415an_setting_parameters__load_controlling_modes(uint16_t value)
{
  const char *_load_controlling_modes[] = {
    "Manual Control",
    "Light ON/OFF",
    "Light ON+ Timer/",
    "Time Control"
  };
  _Static_assert(sizeof(_load_controlling_modes)/sizeof(const char *) == 4, "_load_controlling_modes must have 4 elements");

  _SELECT_ITEM(_load_controlling_modes, "Unknown load controlling modes")
}

static const char *_rs485_epever_tracer6415an_setting_parameters__turn_xx_timing(char *buf, size_t buf_sz, uint16_t sec, uint16_t min, uint16_t hour)
{
  // hhmmss
  // total >= 7
  if (buf_sz > 6) {
    char *ptr = buf;

    bcd_u8(ptr, buf_sz, hour);
    ptr += 2;
    buf_sz -= 2;

    bcd_u8(ptr, buf_sz, min);
    ptr += 2;
    buf_sz -= 2;

    bcd_u8(ptr, buf_sz, sec);

  } else if (buf_sz > 1) {
    buf[0] = '?';
    buf[1] = 0;
  } else if (buf_sz) {
    buf[0] = 0;
  }

  return (const char *)buf;
}

static const char *_rs485_epever_tracer6415an_setting_parameters__device_configure_of_main_power_supply(uint16_t value)
{
  static const char *device_configure_of_main_power_supply[] = {
    "Battery is main",
    "AC-DC power mainly"
  };
  --value;
  _SELECT_ITEM(device_configure_of_main_power_supply, "Unknown power supply")
}

static const char *_rs485_epever_tracer6415an_setting_parameters__battery_rated_voltage_code(uint16_t value)
{
  static const char *battery_rated_voltage_code[] = {
    "12", "24", "36", "48", "60", "110", "120", "220", "240" 
  };

  _SELECT_ITEM(battery_rated_voltage_code, "Invalid Battery Rated Voltage Code")
}

static const char *_rs485_epever_tracer6415an_setting_parameters__default_load_in_manual_mode(uint16_t value)
{
  static const char *default_load_in_manual_mode[] = {
    "OFF", "ON" 
  };

  _SELECT_ITEM(default_load_in_manual_mode, "Unknown default_load_in_manual_mode")
}

static const char *_rs485_epever_tracer6415an_setting_parameters__management_modes_of_battery_charging_and_discharging(uint16_t value)
{
  static const char *management_modes_of_battery_charging_and_discharging[] = {
    "voltage compensation", "SOC" 
  };

  _SELECT_ITEM(management_modes_of_battery_charging_and_discharging, "Unknown management_modes_of_battery_charging_and_discharging")
}

FUNC_AS_JSON(
  rs485_epever_tracer6415an_setting_parameters,
  char temperature_compensation_coeficient[REAL_FROM_U32_TRACER6415AN_PREC];
  char high_volt_disconnect[REAL_FROM_U32_TRACER6415AN_PREC];
  char changing_limit_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char over_voltage_reconnect[REAL_FROM_U32_TRACER6415AN_PREC];
  char equalization_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char boost_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char float_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char boost_reconnect_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char low_voltage_reconnect[REAL_FROM_U32_TRACER6415AN_PREC];
  char under_voltage_recover[REAL_FROM_U32_TRACER6415AN_PREC];
  char under_voltage_warning[REAL_FROM_U32_TRACER6415AN_PREC];
  char low_voltage_disconnect[REAL_FROM_U32_TRACER6415AN_PREC];
  char dischanging_limit_voltage[REAL_FROM_U32_TRACER6415AN_PREC];
  char rtc[RTC_STR_SIZE];
  char battery_temperature_warning_upper_limit[REAL_FROM_U32_TRACER6415AN_PREC];
  char battery_temperature_warning_lower_limit[REAL_FROM_U32_TRACER6415AN_PREC];
  char controller_inner_temperature_upper_limit[REAL_FROM_U32_TRACER6415AN_PREC];
  char controller_inner_temperature_upper_limit_recover[REAL_FROM_U32_TRACER6415AN_PREC];
  char day_time_threshold_vold[REAL_FROM_U32_TRACER6415AN_PREC];
  char light_time_threshold_volt[REAL_FROM_U32_TRACER6415AN_PREC];
  char working_time_length_1[RTC_STR_HOUR_MINUTE_SIZE];
  char working_time_length_2[RTC_STR_HOUR_MINUTE_SIZE];
  char turn_on_timer_1[TURN_ON_TIME_X_SZ];
  char turn_off_timer_1[TURN_ON_TIME_X_SZ];
  char turn_on_timer_2[TURN_ON_TIME_X_SZ];
  char turn_off_timer_2[TURN_ON_TIME_X_SZ];
  char lenght_of_night[RTC_STR_HOUR_MINUTE_SIZE];
  ,
  E_EPEVER_TRACER_6415AN_SETTING_PARAMETERS,
  "{"
  "  \"BatteryType\": \"%s\","
  "  \"BatteryCapacity\": %d,"
  "  \"BatteryCompCoeff\": %s,"
  "  \"HighVoltDisconnect\": %s,"
  "  \"ChargingLimitVoltage\": %s,"
  "  \"OverVoltageReconnect\": %s,"
  "  \"EqualizationVoltage\": %s,"
  "  \"BoostVoltage\": %s,"
  "  \"FloatVoltage\": %s,"
  "  \"BoostReconnectVoltage\": %s,"
  "  \"LowVoltageReconnect\": %s,"
  "  \"UnderVoltageRecover\": %s,"
  "  \"UnderVoltageWarning\": %s,"
  "  \"LowVoltageDisconnect\": %s,"
  "  \"DischangingLimitVoltage\": %s,"
  "  \"RTC\": %s,"
  "  \"BattTempWarnUpperLimit\": %s,"
  "  \"BattTempWarnLowerLimit\": %s,"
  "  \"ControllerInnerTempUpperLimit\": %s,"
  "  \"ControllerInnerTempUpperLimitRecover\": %s,"
  "  \"DTTV\": %s"
  "  \"LightSignalStartupNightDelayTime\": %u,"
  "  \"NTTV\": %s,"
  "  \"LightSignalCloseDayDelayTime\": %u,"
  "  \"LoadControllingModes\": \"%s\","
  "  \"WorkingTimeLength1\": %s,"
  "  \"WorkingTimeLength2\": %s,"
  "  \"TurnOnTiming1\": %s,"
  "  \"TurnOffTiming1\": %s,"
  "  \"TurnOnTiming2\": %s,"
  "  \"TurnOffTiming2\": %s,"
  "  \"BackligthTime\": %d,"
  "  \"LengthOfNight\": %s,"
  "  \"DeviceConfigureOfMainPowerSupply\": \"%s\","
  "  \"BatteryRatedVoltageCode\": %s,"
  "  \"DefaultLoadInManualMode\": %s,"
  "  \"EqualizeDuration\": %d,"
  "  \"BoostDuration\": %d,"
  "  \"DischargingPercentage\": %d,"
  "  \"ChargingPercentage\": %d,"
  "  \"ManagementModesOfBatteryChargingAndDischarging\": \"%s\""
  "}"
  ,
  _rs485_epever_tracer6415an_setting_parameters_battery_type(epever_tracer6415an_setting_parameters_record.battery_type),
  (int)epever_tracer6415an_setting_parameters_record.battery_capacity,
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, temperature_compensation_coeficient, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, high_volt_disconnect, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, changing_limit_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, over_voltage_reconnect, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, equalization_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, boost_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, float_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, boost_reconnect_voltage, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, low_voltage_reconnect, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, under_voltage_recover, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, under_voltage_warning, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, low_voltage_disconnect, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, dischanging_limit_voltage, 100),
  _rs485_epever_tracer6415an_setting_parameters_rtc(rtc, sizeof(rtc)),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, battery_temperature_warning_upper_limit, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, battery_temperature_warning_lower_limit, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, controller_inner_temperature_upper_limit, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, controller_inner_temperature_upper_limit_recover, 100),
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, day_time_threshold_vold, 100),
  (int)epever_tracer6415an_setting_parameters_record.light_signal_startup_night_delay_time,
  REAL_FROM_U32(epever_tracer6415an_setting_parameters_record, light_time_threshold_volt, 100),
  (int)epever_tracer6415an_setting_parameters_record.light_signal_close_day_delay_time,
  _rs485_epever_tracer6415an_setting_parameters__load_controlling_modes(epever_tracer6415an_setting_parameters_record.load_controlling_modes),
  bcd_u16(working_time_length_1, sizeof(working_time_length_1), epever_tracer6415an_setting_parameters_record.working_time_length_1),
  bcd_u16(working_time_length_1, sizeof(working_time_length_2), epever_tracer6415an_setting_parameters_record.working_time_length_2),
  _rs485_epever_tracer6415an_setting_parameters__turn_xx_timing(
    turn_on_timer_1,
    sizeof(turn_on_timer_1),
    epever_tracer6415an_setting_parameters_record.turn_on_timer_1_A,
    epever_tracer6415an_setting_parameters_record.turn_on_timer_1_B,
    epever_tracer6415an_setting_parameters_record.turn_on_timer_1_B
  ),
  _rs485_epever_tracer6415an_setting_parameters__turn_xx_timing(
    turn_off_timer_1,
    sizeof(turn_off_timer_1),
    epever_tracer6415an_setting_parameters_record.turn_off_timer_1_A,
    epever_tracer6415an_setting_parameters_record.turn_off_timer_1_B,
    epever_tracer6415an_setting_parameters_record.turn_off_timer_1_B
  ),
  _rs485_epever_tracer6415an_setting_parameters__turn_xx_timing(
    turn_on_timer_2,
    sizeof(turn_on_timer_2),
    epever_tracer6415an_setting_parameters_record.turn_on_timer_2_A,
    epever_tracer6415an_setting_parameters_record.turn_on_timer_2_B,
    epever_tracer6415an_setting_parameters_record.turn_on_timer_2_B
  ),
  _rs485_epever_tracer6415an_setting_parameters__turn_xx_timing(
    turn_off_timer_2,
    sizeof(turn_off_timer_2),
    epever_tracer6415an_setting_parameters_record.turn_off_timer_2_A,
    epever_tracer6415an_setting_parameters_record.turn_off_timer_2_B,
    epever_tracer6415an_setting_parameters_record.turn_off_timer_2_B
  ),
  (int)epever_tracer6415an_setting_parameters_record.backlight_time,
  bcd_u16(lenght_of_night, sizeof(lenght_of_night), epever_tracer6415an_setting_parameters_record.lenght_of_night),
  _rs485_epever_tracer6415an_setting_parameters__device_configure_of_main_power_supply(
    epever_tracer6415an_setting_parameters_record.device_configure_of_main_power_supply
  ),
  _rs485_epever_tracer6415an_setting_parameters__battery_rated_voltage_code(
    epever_tracer6415an_setting_parameters_record.battery_rated_voltage_code
  ),
  _rs485_epever_tracer6415an_setting_parameters__default_load_in_manual_mode(
    epever_tracer6415an_setting_parameters_record.default_load_on_off_in_manual_mode
  ),
  (int)epever_tracer6415an_setting_parameters_record.equalize_duration,
  (int)epever_tracer6415an_setting_parameters_record.boost_duration,
  (int)epever_tracer6415an_setting_parameters_record.discharge_percentage,
  (int)epever_tracer6415an_setting_parameters_record.charging_percentage,
  _rs485_epever_tracer6415an_setting_parameters__management_modes_of_battery_charging_and_discharging(
    epever_tracer6415an_setting_parameters_record.management_modes_of_battery_charging_and_discharging
  )
)

static void rs485_epever_tracer6415an_rd_switch_values_receive(int status, MB_FUNCTION function, uint8_t *data, uint16_t data_size)
{
  (void)function;

  if ((epever_tracer6415an_err = status) == MASTER_TRANSFER_SUCCESS) {
      epever_tracer6415an_err = 0; // Success
      if ((EP_SWITCH_VALUES_READ_ELEMENTS == data_size) && (function == READ_COILS))
        memcpy(&epever_tracer6415an_switch_values_record._read, data, EP_SWITCH_VALUES_READ_ELEMENTS);
      else if ((data_size == sizeof(epever_tracer6415an_switch_values_record._write._result)) && (function == WRITE_SINGLE_COIL)) {
        memcpy((void *)&epever_tracer6415an_switch_values_record._write._result, data, sizeof(epever_tracer6415an_switch_values_record._write._result));
      } else
        epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_SWITCH_VALUES_ELEM_NOT_MATCH;
  }

  if (tracer6415an_switch_values_cb)
    tracer6415an_switch_values_cb(&epever_tracer6415an_err, &epever_tracer6415an_switch_values_record);
  else
    error_handler(E_EPEVER_TRACER_6415AN_ILLEGAL_CALLBACK_SWITCH_VALUES_RECEIVE);

  tracer6415an_switch_values_cb = NULL;
  sys_unlock(&epever_tracer6415an_lock);
}

int rs485_epever_tracer6415an_rd_switch_values(epever_tracer6415an_switch_values_cb callback, uint32_t wait_unlock_timeout)
{
  TIMEOUT_MS timeout_ms;

  tracer6415an_switch_values_cb = NULL;
  if (sys_try_lock(&epever_tracer6415an_lock, &timeout_ms, wait_unlock_timeout, NULL)) {

    tracer6415an_switch_values_cb = callback;
    epever_tracer6415an_err = MASTER_READ_COILS(EPEVER_TRACER6414AN_SLAVE_ADDRESS, EP_SWITCH_VALUES_INITIAL_ADDRESS, EP_SWITCH_VALUES_ELEMENTS, EPEVER_TRACER6414AN_TIMEOUT, rs485_epever_tracer6415an_rd_switch_values_receive); 

    if (epever_tracer6415an_err) {
      tracer6415an_switch_values_cb = NULL;
      sys_unlock(&epever_tracer6415an_lock);
    }

  } else
    epever_tracer6415an_err = E_EPEVER_TRACER_6415AN_SWITCH_VALUES_BUSY;

  return epever_tracer6415an_err;  
}

FUNC_AS_JSON(
  rs485_epever_tracer6415an_rd_switch_values,
  ,
  E_EPEVER_TRACER_6415AN_RD_SWITCH_VALUES
  ,
  "{"
  "  \"ChargingDevice\": %s,"
  "  \"OutputControlMode\": %s,"
  "  \"ManualControlTheLoad\": %s,"
  "  \"DefaultControlTheLoad\": %s,"
  "  \"EnableLoadTestMode\": %s,"
  "  \"ForceTheLoad\": %s,"
  "  \"RestoreSystemDefaults\": %s,"
  "  \"ClearGeneratingElectricityStatistics\": %s"
  "}"
  ,
  epever_tracer6415an_switch_values_record._read[0]&0b10000000?"On":"Off",
  epever_tracer6415an_switch_values_record._read[0]&0b01000000?"Manual":"Automatic",
  epever_tracer6415an_switch_values_record._read[0]&0b00100000?"Manual on":"Manual off",
  epever_tracer6415an_switch_values_record._read[0]&0b00010000?"Manual on":"Manual off",
  epever_tracer6415an_switch_values_record._read[0]&0b00000100?"Enable":"Disable",
  epever_tracer6415an_switch_values_record._read[0]&0b00000010?"On":"Off",
  epever_tracer6415an_switch_values_record._read[2]&0b00010000?"yes":"no",
  epever_tracer6415an_switch_values_record._read[2]&0b00001000?"Clear":"Not Clear"
)

#undef _SELECT_ITEM
#undef REAL_FROM_U32
