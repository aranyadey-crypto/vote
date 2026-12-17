// Merge into your existing sketch. Sending runs in its own task,
// so a slow network never delays your buttons or fire alarm.
#include <WiFi.h>
#include <HTTPClient.h>

const char* SSID     = "YOUR_WIFI";
const char* PASSWORD = "YOUR_PASSWORD";
const char* URL      = "http://192.168.0.100:3000/api/log";  // your laptop's IP
const char* API_KEY  = "eee-project-key";

struct Event { const char* name; int option; uint32_t at; };
QueueHandle_t events;

// Call this from your code. It returns immediately.
void logEvent(const char* name, int option = 0) {
  Event e = { name, option, millis() };
  xQueueSend(events, &e, 0);
}

void senderTask(void*) {
  Event e;
  for (;;) {
    if (xQueuePeek(events, &e, portMAX_DELAY) != pdTRUE) continue;
    if (WiFi.status() == WL_CONNECTED) {
      HTTPClient http;
      http.begin(URL);
      http.addHeader("Content-Type", "application/json");
      http.addHeader("x-api-key", API_KEY);
      char body[96];
      snprintf(body, sizeof(body), "{\"event\":\"%s\",\"option\":%d,\"age_ms\":%lu}",
               e.name, e.option, (unsigned long)(millis() - e.at));
      int code = http.POST(body);
      http.end();
      if (code == 201) { xQueueReceive(events, &e, 0); continue; }  // delivered
      Serial.printf("Send failed: %d\n", code);
    }
    vTaskDelay(pdMS_TO_TICKS(2000));  // retry later
  }
}

void setup() {
  Serial.begin(115200);
  events = xQueueCreate(50, sizeof(Event));
  WiFi.begin(SSID, PASSWORD);
  xTaskCreate(senderTask, "sender", 8192, NULL, 1, NULL);
  // ...your pinMode() calls
}

void loop() {
  // Keep your existing logic and add these calls where things happen,
  // once per change (not on every pass through loop):
  //   logEvent("vote", 3);        // option 1-6, after debouncing
  //   logEvent("fire_on");        logEvent("fire_off");
  //   logEvent("exit_open");      logEvent("exit_closed");
}
