#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <WiFi.h>
#include <PubSubClient.h>

#define LCD_SDA 13
#define LCD_SCL 14

LiquidCrystal_I2C lcd(0x27, 16, 2);

char keys[4][4] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

byte rowPins[4] = {33, 27, 26, 25};
byte colPins[4] = {32, 21, 22, 23};

Keypad myKeypad = Keypad(makeKeymap(keys), rowPins, colPins, 4, 4);

const char* ssid = "ASUS";
const char* password = "royaljelly";

const char* mqttServer = "mpineda.duckdns.org";
const int mqttPort = 1883;

unsigned long lastLCDUpdate = 0;
const unsigned long LCD_UPDATE_INTERVAL = 150;

#define ESP_MOVE_TOPIC "ttt/move/esp32"
#define STATUS_TOPIC "ttt/status"
#define AVAILABLE_TOPIC "ttt/available"
#define BOARD_TOPIC "ttt/board"

WiFiClient espClient;
PubSubClient client(espClient);

String statusText = "Booting...";
String availableText = "Open: waiting";
String boardText = "---------";
String localNotice = "";
String lastLCDLine0 = "";
String lastLCDLine1 = "";

bool showingBoard = false;
unsigned long localNoticeUntil = 0;
unsigned long lastScrollTime = 0;
int statusScrollIndex = 0;
int availableScrollIndex = 0;

bool i2CAddrTest(uint8_t addr);
void connectWiFi();
void connectMQTT();
void mqttCallback(char* topic, byte* payload, unsigned int length);
void handleKey(char keyPressed);
void publishMove(char keyPressed);
void setLocalNotice(String text, unsigned long durationMs = 1500);
void updateLCD();
void showStatusScreen();
void showBoardScreen();
void printFixedLine(int row, String text);
String scrollWindow(String text, int startIndex);
String boardToDisplay(String boardMessage);

void setup() 
{
  Serial.begin(115200);
  Serial.println("ESP32 Tic-Tac-Toe client starting...");

  Wire.begin(LCD_SDA, LCD_SCL);

  if (!i2CAddrTest(0x27)) 
    lcd = LiquidCrystal_I2C(0x3F, 16, 2);

  lcd.init();
  lcd.backlight();
  lcd.clear();
  lastLCDLine0 = "";
  lastLCDLine1 = "";

  printFixedLine(0, "TTT ESP32 Client");
  printFixedLine(1, "Booting...");

  connectWiFi();

  client.setServer(mqttServer, mqttPort);
  client.setCallback(mqttCallback);

  connectMQTT();

  availableText = "1-9 move # board";
}

void loop() 
{
  if (WiFi.status() != WL_CONNECTED)
    connectWiFi();

  if (!client.connected())
    connectMQTT();

  client.loop();

  char keyPressed = myKeypad.getKey();

  if (keyPressed)
    handleKey(keyPressed);

  if (millis() - lastLCDUpdate >= LCD_UPDATE_INTERVAL)
  {
    lastLCDUpdate = millis();
    updateLCD();
  }
}

void connectWiFi() 
{
  statusText = "WiFi connecting";
  availableText = String(ssid);
  updateLCD();

  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) 
  {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("WiFi connected. IP: ");
  Serial.println(WiFi.localIP());

  statusText = "WiFi connected";
  availableText = WiFi.localIP().toString();
  updateLCD();
  delay(800);
}

void connectMQTT() 
{
  while (!client.connected()) 
  {
    statusText = "MQTT connecting";
    availableText = String(mqttServer);
    updateLCD();

    String clientId = "ESP32-TTT-";
    clientId += String((uint32_t)ESP.getEfuseMac(), HEX);

    Serial.print("Connecting to MQTT broker: ");
    Serial.println(mqttServer);

    if (client.connect(clientId.c_str())) 
    {
      Serial.println("MQTT connected.");

      client.subscribe(STATUS_TOPIC);
      client.subscribe(AVAILABLE_TOPIC);
      client.subscribe(BOARD_TOPIC);

      statusText = "MQTT connected";
      availableText = "Subscribed";
      updateLCD();
      delay(800);
    }
    else 
    {
      Serial.print("MQTT failed, state = ");
      Serial.println(client.state());

      statusText = "MQTT failed";
      availableText = "Retrying...";
      updateLCD();
      delay(3000);
    }
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) 
{
  String message = "";

  for (unsigned int i = 0; i < length; i++)
    message += (char)payload[i];

  String topicName = String(topic);

  Serial.print("MQTT topic: ");
  Serial.print(topicName);
  Serial.print(" message: ");
  Serial.println(message);

  if (topicName == STATUS_TOPIC) 
  {
    statusText = message;
    statusScrollIndex = 0;
  }
  else if (topicName == AVAILABLE_TOPIC) 
  {
    availableText = "Open: " + message;
    availableScrollIndex = 0;
  }
  else if (topicName == BOARD_TOPIC)
    boardText = message;
}

void handleKey(char keyPressed) 
{
  Serial.print("Key pressed: ");
  Serial.println(keyPressed);

  if (keyPressed >= '1' && keyPressed <= '9') 
    publishMove(keyPressed);
  
  else if (keyPressed == '#') 
  {
    showingBoard = !showingBoard;

    if (showingBoard)
      setLocalNotice("Board view", 900);
    else
      setLocalNotice("Status view", 900);
  }
  else
    setLocalNotice("Unused key", 900);
}

void publishMove(char keyPressed) 
{
  char payload[2];
  payload[0] = keyPressed;
  payload[1] = '\0';

  bool sent = client.publish(ESP_MOVE_TOPIC, payload);

  Serial.print("Publish move ");
  Serial.print(payload);
  Serial.print(" -> ");
  Serial.println(sent ? "sent" : "failed");

  if (sent)
    setLocalNotice("Move sent: " + String(keyPressed));
  else
    setLocalNotice("Move failed");
}

void setLocalNotice(String text, unsigned long durationMs) 
{
  localNotice = text;
  localNoticeUntil = millis() + durationMs;
}

void updateLCD() 
{
  if (millis() < localNoticeUntil) 
  {
    printFixedLine(0, localNotice);

    if (showingBoard)
      printFixedLine(1, boardToDisplay(boardText));
    else 
    {
      String line2 = availableText;

      if (line2.length() > 16)
        line2 = scrollWindow(line2, availableScrollIndex);

      printFixedLine(1, line2);
    }
    return;
  }

  if (millis() - lastScrollTime >= 450) 
  {
    lastScrollTime = millis();

    if (statusText.length() > 16) 
    {
      statusScrollIndex++;

      if (statusScrollIndex >= statusText.length() + 3)
        statusScrollIndex = 0;
    }

    if (availableText.length() > 16) 
    {
      availableScrollIndex++;

      if (availableScrollIndex >= availableText.length() + 3)
        availableScrollIndex = 0;
    }
  }

  if (showingBoard)
    showBoardScreen();
  else
    showStatusScreen();
}

void showStatusScreen() 
{
  String line1 = statusText;
  String line2 = availableText;

  if (line1.length() > 16)
    line1 = scrollWindow(line1, statusScrollIndex);

  if (line2.length() > 16)
    line2 = scrollWindow(line2, availableScrollIndex);

  printFixedLine(0, line1);
  printFixedLine(1, line2);
}

void showBoardScreen() 
{
  String compactBoard = boardToDisplay(boardText);

  printFixedLine(0, "Board " + compactBoard);
  printFixedLine(1, "# toggle view");
}

void printFixedLine(int row, String text)
{
  if (text.length() > 16)
    text = text.substring(0, 16);

  while (text.length() < 16)
    text += " ";

  if (row == 0 && text == lastLCDLine0)
    return;

  if (row == 1 && text == lastLCDLine1)
    return;

  lcd.setCursor(0, row);
  lcd.print(text);

  if (row == 0)
    lastLCDLine0 = text;
  else
    lastLCDLine1 = text;
}

String scrollWindow(String text, int startIndex) 
{
  String paddedText = text + "   " + text;

  if (startIndex + 16 > paddedText.length())
    startIndex = 0;

  return paddedText.substring(startIndex, startIndex + 16);
}

String boardToDisplay(String boardMessage) 
{
  String board = boardMessage;

  while (board.length() < 9)
    board += "-";

  String display = "";

  for (int i = 0; i < 9; i++) 
  {
    char square = board[i];

    if (square == '-')
      square = '.';

    display += square;

    if (i == 2 || i == 5)
      display += "/";
  }

  return display;
}

bool i2CAddrTest(uint8_t addr) 
{
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}