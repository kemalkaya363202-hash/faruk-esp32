#include <WiFi.h>
#include <WiFiUdp.h>
#include <Kemalkaya36-project-1_inferencing.h>

const char* ssid = "polat_63";
const char* password = "Elano636465";
const char* udpAddress = "255.255.255.255";
const int udpPort = 4444;

#define MIC_PIN 1
#define LED_PIN 48

#define SAMPLE_RATE 16000
#define CONFIDENCE_THRESHOLD 0.85f
#define RECORD_DURATION_MS 60000
#define UDP_PACKET_SAMPLES 512

WiFiUDP udp;
bool isTriggered = false;
unsigned long triggerStartTime = 0;

static int16_t inference_buffer[EI_CLASSIFIER_RAW_SAMPLE_COUNT];
static int16_t udp_buffer[UDP_PACKET_SAMPLES];
static uint32_t inference_idx = 0;
static uint16_t udp_idx = 0;

int microphone_audio_signal_get_data(size_t offset, size_t length, float *out_ptr) {
    numpy::int16_to_float(&inference_buffer[offset], out_ptr, length);
    return 0;
}

void setup() {
    Serial.begin(115200);
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);
    analogReadResolution(12);
    pinMode(MIC_PIN, INPUT);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
}

void loop() {
    if (isTriggered) {
        if (millis() - triggerStartTime >= RECORD_DURATION_MS) {
            isTriggered = false;
            digitalWrite(LED_PIN, LOW);
            inference_idx = 0;
            udp_idx = 0;
        }
    }

    static unsigned long lastSampleMicros = 0;
    unsigned long currentMicros = micros();
    
    if (currentMicros - lastSampleMicros >= 62) {
        lastSampleMicros = currentMicros;
        int raw = analogRead(MIC_PIN);
        int16_t sample = (int16_t)((raw - 2048) << 4);

        if (!isTriggered) {
            inference_buffer[inference_idx++] = sample;

            if (inference_idx >= EI_CLASSIFIER_RAW_SAMPLE_COUNT) {
                signal_t signal;
                signal.total_length = EI_CLASSIFIER_RAW_SAMPLE_COUNT;
                signal.get_data = &microphone_audio_signal_get_data;

                ei_impulse_result_t result = { 0 };
                EI_IMPULSE_ERROR r = run_classifier(&signal, &result, false);

                if (r == EI_IMPULSE_OK) {
                    for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
                        if (strcmp(result.classification[ix].label, "Faruk") == 0 || 
                            strcmp(result.classification[ix].label, "faruk") == 0) {
                            if (result.classification[ix].value >= CONFIDENCE_THRESHOLD) {
                                isTriggered = true;
                                triggerStartTime = millis();
                                digitalWrite(LED_PIN, HIGH);
                                udp_idx = 0;
                            }
                        }
                    }
                }
                inference_idx = 0;
            }
        } else {
            udp_buffer[udp_idx++] = sample;

            if (udp_idx >= UDP_PACKET_SAMPLES) {
                if (WiFi.status() == WL_CONNECTED) {
                    udp.beginPacket(udpAddress, udpPort);
                    udp.write((uint8_t*)udp_buffer, UDP_PACKET_SAMPLES * sizeof(int16_t));
                    udp.endPacket();
                }
                udp_idx = 0;
            }
        }
    }
}
