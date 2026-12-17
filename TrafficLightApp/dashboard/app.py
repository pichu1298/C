# Dashboard dependencies:
#   Flask serves the web page and the JSON status endpoint.
#   Paho MQTT receives live traffic-light updates from the ESP32.
# Install dependencies: py -m pip install Flask paho-mqtt
# Run the dashboard: py app.py
# Open http://127.0.0.1:5000 in your browser.

from datetime import datetime, timezone
from threading import Lock

import paho.mqtt.client as mqtt
from flask import Flask, jsonify, render_template

# MQTT broker settings. Both the ESP32 and this dashboard must use the same broker.
BROKER_HOST = "localhost"
BROKER_PORT = 1883

# + is a wildcard: this subscribes to traffic/light1/state, traffic/light2/state,
# and any other topic that follows the same traffic/<light-id>/state format.
MQTT_TOPIC = "traffic/+/state"

app = Flask(__name__)

# lights is the dashboard's in-memory state.
# A lock prevents MQTT updates and browser status requests from reading/writing
# the dictionary at the same time.
lights = {}
lights_lock = Lock()


def on_connect(client, userdata, flags, reason_code, properties):
    # Paho calls this callback after a broker connection is established.
    if reason_code.is_failure:
        app.logger.error("MQTT connection failed: %s", reason_code)
        return

    app.logger.info("Connected to MQTT broker")
    client.subscribe(MQTT_TOPIC)


def on_message(client, userdata, message):
    # ESP32 publishes: traffic/<light-id>/state
    # Example:       traffic/light1/state  with payload RED
    topic_parts = message.topic.split("/")
    if len(topic_parts) != 3 or topic_parts[0] != "traffic" or topic_parts[2] != "state":
        return

    light_id = topic_parts[1]
    if not light_id:
        return

    try:
        state = message.payload.decode("utf-8").strip().upper()
    except UnicodeDecodeError:
        app.logger.warning("Ignoring non-UTF-8 state on %s", message.topic)
        return

    if state not in {"RED", "YELLOW", "GREEN"}:
        app.logger.warning("Ignoring invalid state for %s: %r", light_id, state)
        return

    # Record when this dashboard received the state. This is returned to the browser.
    updated_at = datetime.now(timezone.utc).isoformat(timespec="seconds")
    with lights_lock:
        lights[light_id] = {"state": state, "updated_at": updated_at}


@app.get("/")
def index():
    # Loads dashboard/templates/index.html.
    return render_template("index.html")


@app.get("/status")
def status():
    # The browser polls this endpoint every 500 ms for the latest light states.
    with lights_lock:
        current_lights = {
            light_id: dict(details) for light_id, details in lights.items()
        }
    return jsonify(current_lights)


def start_mqtt():
    # VERSION2 uses Paho MQTT v2 callback functions.
    client = mqtt.Client(
        callback_api_version=mqtt.CallbackAPIVersion.VERSION2,
        client_id="traffic-light-dashboard",
    )
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(BROKER_HOST, BROKER_PORT, keepalive=60)
    client.loop_start()
    return client


if __name__ == "__main__":
    mqtt_client = start_mqtt()
    try:
        app.run(host="127.0.0.1", port=5000, threaded=True, use_reloader=False)
    finally:
        mqtt_client.loop_stop()
        mqtt_client.disconnect()
