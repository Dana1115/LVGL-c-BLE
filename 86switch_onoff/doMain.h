#include <time.h>
#include "lvgl.h"
#include "ui.h"
#include "ArduinoJson.h"
// #include "NtpClientLib.h"
#include "HTTPClient.h"
// #include "ArduinoZlib.h"
// #include "WeatherNow.h"
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEAddress.h>

String getIps(void);

void ui_main(void);

void do_main_ui_init(void);

void scan_ble_task(void *pvParameters);
void connect_ble_task(void *pvParameters);
void ui_event_Key_Ok(lv_event_t *e);
void ui_event_Button_scan(lv_event_t *e);
void create_ble_table();
void update_ble_table(uint8_t* data, size_t len);
void create_toggle_button();
static void toggle_btn_event_handler(lv_event_t* e);
// void scan_wifi_task(void *pvParameters);

void ui_event_Key_Ok(lv_event_t *e);

void ui_event_Button_scan(lv_event_t *e);

// void connect_wifi_task(void *pvParameters);

void getWeather(void *pvParameters);

void getNtpTime(void *pvParameters);

float *getCityPosition(String ips);

// void ui_event_All_on(lv_event_t *e);

// void ui_event_All_off(lv_event_t *e);

// void ui_event_light1(lv_event_t *e);

// void ui_event_light2(lv_event_t *e);

// void ui_event_light3(lv_event_t *e);

// boolean get_light1_status();

// boolean get_light2_status();

// boolean get_light3_status();

// extern "C" void init_light();
#ifdef __cplusplus
extern "C" {
#endif

void init_light(void);
void ui_event_Image16(lv_event_t *e);
void ui_event_Image17(lv_event_t *e);
void ui_event_All_on(lv_event_t *e);
void ui_event_All_off(lv_event_t *e);
void ui_event_light1(lv_event_t *e);
void ui_event_light2(lv_event_t *e);
void ui_event_light3(lv_event_t *e);
boolean get_light1_status();
boolean get_light2_status();
boolean get_light3_status();

#ifdef __cplusplus
}
#endif

