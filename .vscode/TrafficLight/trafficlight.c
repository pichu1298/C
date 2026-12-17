#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define RED_LIGHT_PIN GPIO_NUM_18
#define YELLOW_LIGHT_PIN GPIO_NUM_19
#define GREEN_LIGHT_PIN GPIO_NUM_21

#define OTHER_RED_LIGHT_PIN GPIO_NUM_22
#define Other_YELLOW_LIGHT_PIN GPIO_NUM_23
#define OTHER_GREEN_LIGHT_PIN GPIO_NUM_25

static const char *TAG = "trafficlight";

//mosquitto attempt?
#include "mqtt_client.h"

static esp_mqtt_client_handle_t mqtt_client;

static void start_mqtt(void)
{
    esp_mqtt_client_config_t config = {
        .broker.address.uri = "mqtt://192.168.1.50:1883",
    };

    mqtt_client = esp_mqtt_client_init(&config);
    esp_mqtt_client_start(mqtt_client);
}

//wifi stuff
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_wifi.h"

#define WIFI_SSID "your-wifi-name"
#define WIFI_PASSWORD "your-wifi-password"

static bool mqtt_connected = false;

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "Disconnected from Wi-Fi, retrying...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "Connected to Wi-Fi");
        start_mqtt();
    }
}

static void start_wifi(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_config));

    ESP_ERROR_CHECK(esp_event_handler_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));
idf.py --version
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASSWORD,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

//traffic lights

struct TrafficLight {
    gpio_num_t red_pin;
    gpio_num_t yellow_pin;
    gpio_num_t green_pin;
};


//Wait a moment cant i just store each traffic light as a struct and use the lights...


void app_main(void){
    //initial setup
    struct TrafficLight tl_one = {RED_LIGHT_PIN, YELLOW_LIGHT_PIN, GREEN_LIGHT_PIN};
    struct TrafficLight tl_two = {OTHER_RED_LIGHT_PIN, Other_YELLOW_LIGHT_PIN, OTHER_GREEN_LIGHT_PIN};

    //reset all pins
    gpio_reset_pin(tl_one.red_pin);
    gpio_reset_pin(tl_one.yellow_pin);
    gpio_reset_pin(tl_one.green_pin);

    gpio_reset_pin(tl_two.red_pin);
    gpio_reset_pin(tl_two.yellow_pin);
    gpio_reset_pin(tl_two.green_pin);
        
    //set all pins as output
    gpio_set_direction(tl_one.red_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_one.yellow_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_one.green_pin, GPIO_MODE_OUTPUT);

    gpio_set_direction(tl_two.red_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_two.yellow_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_two.green_pin, GPIO_MODE_OUTPUT);

    while (1){
        //turn on green light for tl one for 5 seconds.
        //red light for tl two should be on for 5 seconds.
        gpio_set_level(tl_two.yellow_pin, 0);
        
        gpio_set_level(tl_one.red_pin, 0);
        gpio_set_level(tl_one.green_pin, 1);

        gpio_set_level(tl_two.red_pin, 1);

        vTaskDelay(pdMS_TO_TICKS(5000));
        
        // turn yellow light on tl one for two seconds while keeping red light the same

        gpio_set_level(tl_one.green_pin, 0);
        gpio_set_level(tl_one.yellow_pin, 1);

        vTaskDelay(pdMS_TO_TICKS(2000));

        //turn on red light for tl one for 5 seconds while tl two turns on green light for 5 seconds

        gpio_set_level(tl_one.yellow_pin, 0);
        gpio_set_level(tl_one.red_pin, 1);

        gpio_set_level(tl_two.red_pin, 0);
        gpio_set_level(tl_two.green_pin, 1);
        vTaskDelay(pdMS_TO_TICKS(5000));

        //tl two yellow light for two seconds and keep tl one red light on for 2 seconds...
        
        gpio_set_level(tl_two.green_pin, 0);
        gpio_set_level(tl_two.yellow_pin, 1);

        vTaskDelay(pdMS_TO_TICKS(2000));

    }
    
}