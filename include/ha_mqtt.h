#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

class HaMqtt {
public:
    using RefreshCallback = void (*)();
    using MessageCallback = void (*)(const String& text);

    HaMqtt();

    void begin(RefreshCallback onRefresh, MessageCallback onMessage);
    void loop();
    void reconnect();

    bool isConnected();
    void publishState(float temperatureC, bool tempValid, float humidityPct, bool humidValid);
    void publishButtonEvent(uint8_t buttonIndex, const char* eventType);
    void refreshDiscovery();

private:
    WiFiClient _wifiClient;
    PubSubClient _mqtt;

    String _deviceId;
    String _baseTopic;
    String _stateTopic;
    String _availTopic;
    String _cmdRefreshTopic;
    String _cmdTextTopic;
    String _stateTextTopic;

    uint32_t _lastConnectAttemptMs;
    RefreshCallback _onRefresh;
    MessageCallback _onMessage;

    void tryConnect();
    void publishDiscovery();
    void handleMessage(char* topic, byte* payload, unsigned int length);

    static HaMqtt* _instance;
    static void mqttCallbackTrampoline(char* topic, byte* payload, unsigned int length);
};
