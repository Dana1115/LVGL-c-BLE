#include "doMain.h"
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEAddress.h>
#include <cstdlib>   // для malloc / free
#include <string>
#include <sstream>
#include <vector>
#include <cstdlib>   // для strtof
// Глобальные переменные BLE
static BLEAdvertisedDevice* selectedDevice = nullptr;
static BLEClient* pClient = nullptr;
static BLERemoteCharacteristic* pRemoteCharRead = nullptr;
static BLERemoteCharacteristic* pRemoteCharWrite = nullptr;
static bool bleConnected = false;

// Элементы интерфейса
static lv_obj_t* ui_Table = nullptr;
static lv_obj_t* ui_BtnToggle = nullptr;
static bool toggleState = false; // false = OFF, true = ON
static String pinCode = "";   // для хранения введённого PIN
// UUID
static const char* CHAR_UUID  = "0000a002-0000-1000-8000-00805f9b34fb";
static const char* CHAR_READ_UUID  = "0000c305-0000-1000-8000-00805f9b34fb";
static const char* CHAR_WRITE_UUID = "0000c302-0000-1000-8000-00805f9b34fb";

// -------------------------------------------------------------------
// Callback для отслеживания состояния BLE‑подключения
// -------------------------------------------------------------------
class MyClientCallback : public BLEClientCallbacks {
    void onConnect(BLEClient* pclient) override {
        Serial.println("BLE connected");
    }

    void onDisconnect(BLEClient* pclient) override {
        Serial.println("BLE disconnected");
        bleConnected = false;
        pClient = nullptr;
        pRemoteCharRead = nullptr;
        pRemoteCharWrite = nullptr;

        // Все операции с интерфейсом выполняем в главном потоке LVGL
        lv_async_call([](void*) {
            // Переходим на экран выбора устройства (ui_Screen1)
            _ui_screen_change(&ui_Screen1, LV_SCR_LOAD_ANIM_FADE_ON, 500, 0, &ui_Screen1_screen_init);

            // Показываем кнопку сканирования (если была скрыта)
            lv_obj_clear_flag(ui_Button2, LV_OBJ_FLAG_HIDDEN);

            // Удаляем кнопку и таблицу, созданные на ui_Screen11 (если они ещё существуют)
            if (ui_BtnToggle) {
                lv_obj_del(ui_BtnToggle);
                ui_BtnToggle = nullptr;
            }
            if (ui_Table) {
                lv_obj_del(ui_Table);
                ui_Table = nullptr;
            }

            // Обновляем текстовый статус
            lv_label_set_text(ui_Label12, "Disconnected");
        }, nullptr);
    }
};
// Класс для обработки уведомлений от характеристики чтения

// -------------------------------------------------------------------
// Создание таблицы для отображения 8 значений
// -------------------------------------------------------------------
void create_ble_table() {
    if (ui_Table == nullptr) {
        ui_Table = lv_table_create(ui_Screen11);   // было ui_Screen1
        lv_obj_set_size(ui_Table, lv_pct(100), lv_pct(80));  // растягиваем на 80% высоты экрана
        lv_obj_align(ui_Table, LV_ALIGN_TOP_MID, 0, 10);     // небольной отступ сверху
        lv_table_set_col_width(ui_Table, 0, 50);
        lv_table_set_col_width(ui_Table, 1, lv_pct(100) - 60); // вторая колонка на всю ширину
        lv_table_set_cell_value(ui_Table, 0, 0, "#");
        lv_table_set_cell_value(ui_Table, 0, 1, "Value");
    }
}

// -------------------------------------------------------------------
// Обновление таблицы прочитанными данными
// -------------------------------------------------------------------
// -------------------------------------------------------------------
// Обновление таблицы прочитанными данными с преобразованием
// -------------------------------------------------------------------
void update_ble_table(uint8_t* data, size_t len) {
    create_ble_table();

    // Преобразуем байты в строку (предполагаем текстовые данные)
    std::string received(reinterpret_cast<char*>(data), len);
    Serial.printf("Received string: %s\n", received.c_str());

    // Разбиваем строку на токены (сначала по ';', затем по ',')
    std::vector<std::string> tokens;
    std::stringstream ss(received);
    std::string part;
    while (std::getline(ss, part, ';')) {
        std::stringstream ss2(part);
        std::string token;
        while (std::getline(ss2, token, ',')) {
            tokens.push_back(token);
        }
    }

    int numValues = tokens.size();
    if (numValues > 8) numValues = 8; // ограничим 8 строками

    for (int i = 0; i < numValues; i++) {
        // Преобразуем строку в число с плавающей точкой
        char* end;
        float val = strtof(tokens[i].c_str(), &end);
        if (end == tokens[i].c_str()) {
            // Ошибка преобразования – пропускаем строку
            lv_table_set_cell_value(ui_Table, i + 1, 0, "");
            lv_table_set_cell_value(ui_Table, i + 1, 1, "");
            continue;
        }

        // Применяем преобразования согласно Java‑коду
        if (i == 0) val = val / 10.0f;
        else if (i == 3) val = val / 100.0f;
        else if (i == 6) val = val / 1000.0f;
        else if (i == 7) val = val / 10000.0f;

        char val_str[32];
        snprintf(val_str, sizeof(val_str), "%.2f", val); // два знака после запятой
        lv_table_set_cell_value_fmt(ui_Table, i + 1, 0, "%d", i + 1);
        lv_table_set_cell_value(ui_Table, i + 1, 1, val_str);
    }

    // Очищаем оставшиеся строки (если значений меньше 8)
    for (int i = numValues; i < 8; i++) {
        lv_table_set_cell_value(ui_Table, i + 1, 0, "");
        lv_table_set_cell_value(ui_Table, i + 1, 1, "");
    }
}

// -------------------------------------------------------------------
// Обработчик кнопки ON/OFF
// -------------------------------------------------------------------
static void toggle_btn_event_handler(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (pRemoteCharWrite != nullptr && pClient != nullptr && pClient->isConnected()) {
            toggleState = !toggleState;                     // меняем состояние
            uint16_t value = toggleState ? 77 : 66;         // ON → 77, OFF → 66

            // Отправляем как 16-битное значение (little-endian)
            uint8_t data[2];
            data[0] = value & 0xFF;        // младший байт
            data[1] = (value >> 8) & 0xFF; // старший байт
            pRemoteCharWrite->writeValue(data, 2);

            lv_label_set_text(lv_obj_get_child(ui_BtnToggle, 0), toggleState ? "ON" : "OFF");
        }
    }
}
// -------------------------------------------------------------------
// Создание кнопки переключения
// -------------------------------------------------------------------
void create_toggle_button() {
    if (ui_BtnToggle == nullptr) {
        ui_BtnToggle = lv_btn_create(ui_Screen11);   // было ui_Screen1
        lv_obj_set_size(ui_BtnToggle, 120, 50);
        lv_obj_align(ui_BtnToggle, LV_ALIGN_BOTTOM_MID, 0, -20);
        lv_obj_add_event_cb(ui_BtnToggle, toggle_btn_event_handler, LV_EVENT_CLICKED, nullptr);
        lv_obj_t* label = lv_label_create(ui_BtnToggle);
        lv_label_set_text(label, "OFF");
        lv_obj_center(label);
    }
}

// -------------------------------------------------------------------
// Задача сканирования BLE устройств (заменяет сканирование Wi‑Fi)
// -------------------------------------------------------------------
void scan_ble_task(void *pvParameters) {
    lv_label_set_text(ui_Label12, "Scanning BLE...");

    BLEDevice::init("");
    BLEScan* pBLEScan = BLEDevice::getScan();
    pBLEScan->setActiveScan(true);
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(99);
    BLEScanResults foundDevices = pBLEScan->start(5, false); // 5 секунд сканирования

    int count = foundDevices.getCount();
    Serial.printf("Found %d BLE devices\n", count);

    String deviceList = "";
    for (int i = 0; i < count; i++) {
        BLEAdvertisedDevice device = foundDevices.getDevice(i);
        String name = device.getName().c_str();
        if (name.length() == 0) name = "Unknown";
        String addr = device.getAddress().toString().c_str();
        deviceList += name + " (" + addr + ")\n";
        Serial.printf("%d: %s [%s]\n", i, name.c_str(), addr.c_str());
    }

    lv_dropdown_set_options(ui_Dropdown2, deviceList.c_str());
    lv_label_set_text(ui_Label12, "Select device and enter PIN (if any)");
    vTaskDelete(NULL);
}

// -------------------------------------------------------------------
// Задача подключения к выбранному BLE устройству
// -------------------------------------------------------------------
void connect_ble_task(void *pvParameters) {
    // Получаем выбранную строку из выпадающего списка
    char buf[128];
    lv_dropdown_get_selected_str(ui_Dropdown2, buf, sizeof(buf));
    String selected = String(buf);

    // Извлекаем MAC‑адрес из формата "Name (aa:bb:cc:dd:ee:ff)"
    int start = selected.indexOf('(');
    int end   = selected.indexOf(')');
    if (start == -1 || end == -1) {
        lv_label_set_text(ui_Label12, "Invalid selection");
        vTaskDelete(NULL);
    }
    String addrStr = selected.substring(start + 1, end);
    Serial.printf("Connecting to %s\n", addrStr.c_str());
    lv_label_set_text(ui_Label12, "Connecting...");

    BLEAddress addr(addrStr.c_str());
    BLEDevice::init("");
    pClient = BLEDevice::createClient();
    pClient->setClientCallbacks(new MyClientCallback());

    if (!pClient->connect(addr)) {
        Serial.println("Connection failed");
        lv_label_set_text(ui_Label12, "Connection failed");
        pClient = nullptr;
        vTaskDelete(NULL);
    }

    Serial.println("Connected to BLE device");
    bleConnected = true;

    // Получаем сервис, содержащий характеристику для чтения
    BLERemoteService* pServiceRead = pClient->getService(CHAR_UUID);
    if (pServiceRead == nullptr) {
        Serial.println("Read service not found");
        lv_label_set_text(ui_Label12, "Read service not found");
        pClient->disconnect();
        pClient = nullptr;
        vTaskDelete(NULL);
    }

    pRemoteCharRead = pServiceRead->getCharacteristic(CHAR_READ_UUID);
    if (pRemoteCharRead == nullptr) {
        Serial.println("Read characteristic not found");
        lv_label_set_text(ui_Label12, "Read char not found");
        pClient->disconnect();
        pClient = nullptr;
        vTaskDelete(NULL);
    }
// Подписка на уведомления, если характеристика их поддерживает
if (pRemoteCharRead->canNotify()) {
   // Подписка на уведомления через лямбда-функцию
if (pRemoteCharRead->canNotify()) {
    pRemoteCharRead->registerForNotify([](BLERemoteCharacteristic* pChar, uint8_t* pData, size_t len, bool isNotify) {
        Serial.printf("Notification received (%d bytes)\n", len);
        if (pData && len > 0) {
            // Структура для передачи данных в главный поток LVGL
            struct NotifyData {
                uint8_t* data;
                size_t len;
            };
            
            // Выделяем память под структуру
            NotifyData* nd = (NotifyData*)malloc(sizeof(NotifyData));
            if (nd) {
                // Выделяем память под копию данных
                nd->data = (uint8_t*)malloc(len);
                if (nd->data) {
                    memcpy(nd->data, pData, len);
                    nd->len = len;
                    
                    // Асинхронно обновляем таблицу в главном потоке
                    lv_async_call([](void* user_data) {
                        NotifyData* params = (NotifyData*)user_data;
                        update_ble_table(params->data, params->len);
                        free(params->data);
                        free(params);
                    }, nd);
                } else {
                    free(nd); // не удалось выделить память под данные
                }
            }
        }
    });
    Serial.println("Subscribed to notifications");
}
    Serial.println("Subscribed to notifications");
}
    // Читаем данные
    std::string value = pRemoteCharRead->readValue();
    Serial.printf("Read %d bytes\n", value.length());
    if (value.length() > 0) {
        update_ble_table((uint8_t*)value.data(), value.length());
    }

    // Получаем сервис для записи
    BLERemoteService* pServiceWrite = pClient->getService(CHAR_UUID);
    if (pServiceWrite == nullptr) {
        Serial.println("Write service not found");
        lv_label_set_text(ui_Label12, "Write service not found");
        pClient->disconnect();
        pClient = nullptr;
        vTaskDelete(NULL);
    }

    pRemoteCharWrite = pServiceWrite->getCharacteristic(CHAR_WRITE_UUID);
    if (pRemoteCharWrite == nullptr) {
        Serial.println("Write characteristic not found");
        lv_label_set_text(ui_Label12, "Write char not found");
        pClient->disconnect();
        pClient = nullptr;
        vTaskDelete(NULL);
    }

    // Создаём кнопку переключения
    create_toggle_button();

    // Переходим на главный экран
_ui_screen_change(&ui_Screen11, LV_SCR_LOAD_ANIM_FADE_ON, 500, 0, &ui_Screen11_screen_init);

// Создаём таймер для отложенного построения интерфейса (после загрузки экрана)
lv_timer_t* ui_timer = lv_timer_create([](lv_timer_t* t) {
    create_ble_table();
    create_toggle_button();
    lv_label_set_text(ui_Label12, "Connected");
    lv_timer_del(t);
}, 600, NULL);  // 600 мс – чуть больше времени анимации

vTaskDelete(NULL);
}

// -------------------------------------------------------------------
// Обработчик кнопки сканирования (был для Wi‑Fi, теперь для BLE)
// -------------------------------------------------------------------
void ui_event_Button_scan(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        xTaskCreatePinnedToCore(scan_ble_task, "scan_ble_task", 8192, NULL, 1, NULL, 1);
    }
}

// -------------------------------------------------------------------
// Обработчик клавиши "Готово" – запуск подключения к BLE
// -------------------------------------------------------------------
void ui_event_Key_Ok(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_READY) {
        lv_obj_add_flag(ui_Button2, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(ui_Label12, "Connecting...");
        lv_obj_clear_state(ui_TextArea1, LV_STATE_FOCUSED);

        // Сохраняем PIN из текстового поля
        const char* pin_text = lv_textarea_get_text(ui_TextArea1);
        pinCode = String(pin_text);
        Serial.printf("PIN entered: %s\n", pinCode.c_str());

        xTaskCreatePinnedToCore(connect_ble_task, "connect_ble_task", 8192, NULL, 0, NULL, 1);
    }
}
// -------------------------------------------------------------------
// Инициализация интерфейса (вызывается из ui_main)
// -------------------------------------------------------------------
void do_main_ui_init(void) {
    lv_keyboard_set_textarea(ui_Keyboard4, ui_TextArea1);
    lv_obj_add_event_cb(ui_Button2, ui_event_Button_scan, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(ui_Keyboard4, ui_event_Key_Ok, LV_EVENT_READY, NULL);

    // Можно оставить или удалить обработчики для светодиодов – они не мешают
    // lv_obj_add_event_cb(ui_Image30, ui_event_light1, LV_EVENT_CLICKED, NULL);
    // ...
}

// -------------------------------------------------------------------
// Главная функция, вызываемая из setup
// -------------------------------------------------------------------
 void ui_main(void) {
    init_light();       // инициализация пинов светодиодов (если нужны)
    ui_init();          // инициализация экранов из SquareLine Studio
    do_main_ui_init();  // наши дополнительные настройки
}
extern "C" {
    void init_light() {
        // Пустая заглушка, так как функция больше не используется
    }

    void ui_event_Image16(lv_event_t *e) {
        // Заглушка
    }

    void ui_event_Image17(lv_event_t *e) {
        // Заглушка
    }

    void ui_event_All_on(lv_event_t *e) {
        // Заглушка
    }

    void ui_event_All_off(lv_event_t *e) {
        // Заглушка
    }

    void ui_event_light1(lv_event_t *e) {
        // Заглушка
    }

    void ui_event_light2(lv_event_t *e) {
        // Заглушка
    }

    void ui_event_light3(lv_event_t *e) {
        // Заглушка
    }

    boolean get_light1_status() {
        return false;
    }

    boolean get_light2_status() {
        return false;
    }

    boolean get_light3_status() {
        return false;
    }
}