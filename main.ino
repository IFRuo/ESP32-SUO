#include <WiFi.h>

const uint8_t LOCK_PIN = 15;     // 控制继电器
const uint8_t LED_PIN = 2;
const char targetMacStr[] = "AA:BB:CC:DD:EE:FF"; // 目标手机真实MAC

unsigned long lastSeen = 0;
const unsigned long holdMs = 9000; // 9秒后认为离开

bool lockState = true;

uint8_t targetMac[6];
bool parseMac(const char *s, uint8_t *mac) {
  if (strlen(s) != 17) return false;
  int v[6];
  if (sscanf(s, "%x:%x:%x:%x:%x:%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6)
    return false;
  for (int i=0; i<6; ++i) mac[i]= (uint8_t)v[i];
  return true;
}

void doLock() {
  if (!lockState) {
    digitalWrite(LOCK_PIN, HIGH); // 视继电器类型
    digitalWrite(LED_PIN, LOW);
    lockState = true;
    Serial.println("Locked");
  }
}
void doUnlock() {
  if (lockState) {
    digitalWrite(LOCK_PIN, LOW);
    digitalWrite(LED_PIN, HIGH);
    lockState = false;
    Serial.println("Unlocked");
  }
}

static void wifi_sniffer_packet(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return;
  wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t*)buf;
  const uint8_t *frame = pkt->payload;
  uint8_t frame_ctrl0 = frame[0];
  uint8_t subtype = (frame_ctrl0 >> 4) & 0x0F;
  if (subtype != 4) return; // 4=Probe Request
  const uint8_t *src = frame + 10;
  if (memcmp(src, targetMac, 6) == 0) {
    lastSeen = millis();
    // debug输出
    Serial.printf("Found target phone (%02X:%02X:%02X:%02X:%02X:%02X) at %lu\n",
      src[0],src[1],src[2],src[3],src[4],src[5], lastSeen);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LOCK_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  doLock();

  if (!parseMac(targetMacStr, targetMac)) {
    Serial.println("目标MAC格式错误");
    while(true);
  }

  WiFi.mode(WIFI_MODE_NULL);
  wifi_promiscuous_enable(true);
  wifi_set_promiscuous_rx_cb(&wifi_sniffer_packet);
  wifi_set_channel(1); // 可按需切换，或定时快速扫频
  Serial.println("Promiscuous mode started");
}

void loop() {
  unsigned long now = millis();
  if (now - lastSeen < holdMs) {
    doUnlock();
  } else {
    doLock();
  }
  // 频繁扫频（强建议）
  static unsigned long lastFreqSwitch = 0;
  if (now - lastFreqSwitch > 1000) {
    lastFreqSwitch = now;
    static int ch = 1;
    ch = ch % 13 + 1;
    wifi_set_channel(ch);
  }
  delay(200);
}  