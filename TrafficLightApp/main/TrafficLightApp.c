#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "wifi.h"

#define BROKER_URI "mqtt://192.168.137.1:1883" // Replace with your PC's LAN IP.

#define RED_LIGHT_PIN GPIO_NUM_18
#define YELLOW_LIGHT_PIN GPIO_NUM_19
#define GREEN_LIGHT_PIN GPIO_NUM_21

#define OTHER_RED_LIGHT_PIN GPIO_NUM_22
#define Other_YELLOW_LIGHT_PIN GPIO_NUM_23
#define OTHER_GREEN_LIGHT_PIN GPIO_NUM_25

struct TrafficLight {
    const char *id;
    gpio_num_t red_pin;
    gpio_num_t yellow_pin;
    gpio_num_t green_pin;
    const char *state;
};

static struct TrafficLight tl_one = {
    "light1", RED_LIGHT_PIN, YELLOW_LIGHT_PIN, GREEN_LIGHT_PIN, "UNKNOWN"
};
static struct TrafficLight tl_two = {
    "light2", OTHER_RED_LIGHT_PIN, Other_YELLOW_LIGHT_PIN, OTHER_GREEN_LIGHT_PIN, "UNKNOWN"
};

static const char *TAG = "traffic_light";
static esp_mqtt_client_handle_t mqtt_client;
static bool mqtt_connected;

static void publish_light_state(const struct TrafficLight *light)
{
    if (!mqtt_connected) {
        return;
    }

    char topic[64];
    snprintf(topic, sizeof(topic), "traffic/%s/state", light->id);

    // Send the light state to this MQTT topic; length 0 uses the full string,
    // QoS 1 requests delivery confirmation, and retain keeps the latest state.
    int message_id = esp_mqtt_client_publish(
        mqtt_client, topic, light->state, 0, 1, 1);
    if (message_id < 0) {
        ESP_LOGE(TAG, "Failed to publish state for %s", light->id);
    }
}

static void set_light_state(struct TrafficLight *light, const char *state)
{
    if (strcmp(light->state, state) == 0) {
        return;
    }

    int red_level = 0;
    int yellow_level = 0;
    int green_level = 0;

    if (strcmp(state, "RED") == 0) {
        red_level = 1;
    } else if (strcmp(state, "YELLOW") == 0) {
        yellow_level = 1;
    } else if (strcmp(state, "GREEN") == 0) {
        green_level = 1;
    } else {
        ESP_LOGE(TAG, "Invalid state for %s: %s", light->id, state);
        return;
    }

    gpio_set_level(light->red_pin, red_level);
    gpio_set_level(light->yellow_pin, yellow_level);
    gpio_set_level(light->green_pin, green_level);

    light->state = state;
    ESP_LOGI(TAG, "%s -> %s", light->id, light->state);
    publish_light_state(light);
}

static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    (void)handler_args;
    (void)base;
    (void)event_data;

    if (event_id == MQTT_EVENT_CONNECTED) {
        mqtt_connected = true;
        ESP_LOGI(TAG, "Connected to MQTT broker");
        publish_light_state(&tl_one);
        publish_light_state(&tl_two);
    } else if (event_id == MQTT_EVENT_DISCONNECTED) {
        mqtt_connected = false;
        ESP_LOGW(TAG, "Disconnected from MQTT broker");
    } else if (event_id == MQTT_EVENT_ERROR) {
        ESP_LOGE(TAG, "MQTT connection error");
    }
}

static void initialize_mqtt(void)
{
    const esp_mqtt_client_config_t mqtt_config = {
        .broker.address.uri = BROKER_URI,
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_config);
    ESP_ERROR_CHECK(mqtt_client == NULL ? ESP_FAIL : ESP_OK);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(
        mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(mqtt_client));
}

void app_main(void)
{
    esp_err_t nvs_result = nvs_flash_init();
    if (nvs_result == ESP_ERR_NVS_NO_FREE_PAGES ||
        nvs_result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_result = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs_result);

    // Reset all pins and set them as outputs.
    gpio_reset_pin(tl_one.red_pin);
    gpio_reset_pin(tl_one.yellow_pin);
    gpio_reset_pin(tl_one.green_pin);
    gpio_reset_pin(tl_two.red_pin);
    gpio_reset_pin(tl_two.yellow_pin);
    gpio_reset_pin(tl_two.green_pin);

    gpio_set_direction(tl_one.red_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_one.yellow_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_one.green_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_two.red_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_two.yellow_pin, GPIO_MODE_OUTPUT);
    gpio_set_direction(tl_two.green_pin, GPIO_MODE_OUTPUT);

    // Start with both traffic lights red.
    set_light_state(&tl_one, "RED");
    set_light_state(&tl_two, "RED");

    wifi_init_sta();
    initialize_mqtt();

    while (true) {
        // Light 1 green for 5 seconds; light 2 stays red.
        set_light_state(&tl_two, "RED");
        set_light_state(&tl_one, "GREEN");
        vTaskDelay(pdMS_TO_TICKS(5000));

        // Light 1 yellow for 2 seconds; light 2 stays red.
        set_light_state(&tl_one, "YELLOW");
        vTaskDelay(pdMS_TO_TICKS(2000));

        // Light 1 turns red before light 2 turns green.
        set_light_state(&tl_one, "RED");
        set_light_state(&tl_two, "GREEN");
        vTaskDelay(pdMS_TO_TICKS(5000));

        // Light 2 yellow for 2 seconds; light 1 stays red.
        set_light_state(&tl_two, "YELLOW");
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
