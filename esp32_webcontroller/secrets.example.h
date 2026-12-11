#ifndef SECRETS_H
#define SECRETS_H

const char *ssid = "CenturyLink5524";
const char *password = "d6eeb78fh3dafd";

// MQTT broker (mosquitto). Empty username = anonymous auth;
// fill in mqtt_username/mqtt_password once authentication is enabled
// on the broker.
const char *mqtt_broker_host = "192.168.0.41";
const int mqtt_broker_port = 1883;
const char *mqtt_username = "";
const char *mqtt_password = "";

#endif