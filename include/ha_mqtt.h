#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

class HaMqtt {
public:
    using RefreshCallback       = void (*)();
    using MessageCallback       = void (*)(const String& text);
    using UpdateInstallCallback = void (*)();

    HaMqtt();

    void begin(RefreshCallback onRefresh,
               MessageCallback onMessage,
               UpdateInstallCallback onUpdateInstall = nullptr);
    void loop();
    void reconnect();

    bool isConnected();
    void setDeviceModel(const String& model);
    void publishState(float temperatureC, bool tempValid, float humidityPct, bool humidValid);
    void publishButtonEvent(uint8_t buttonIndex, const char* eventType);
    void publishUpdateState(const char* installedVersion,
                            const char* latestVersion,
                            const char* releaseUrl,
                            bool inProgress,
                            uint8_t updatePercentage);
    void refreshDiscovery();

private:
    WiFiClient _wifiClient;
    PubSubClient _mqtt;

    String _deviceId;
    String _deviceModel;
    String _baseTopic;
    String _stateTopic;
    String _availTopic;
    String _cmdRefreshTopic;
    String _cmdTextTopic;
    String _stateTextTopic;
    String _updateStateTopic;
    String _updateCmdTopic;

    uint32_t _lastConnectAttemptMs;
    RefreshCallback _onRefresh;
    MessageCallback _onMessage;
    UpdateInstallCallback _onUpdateInstall;

    void tryConnect();
    void publishDiscovery();
    void handleMessage(char* topic, byte* payload, unsigned int length);

    static HaMqtt* _instance;
    static void mqttCallbackTrampoline(char* topic, byte* payload, unsigned int length);
};
