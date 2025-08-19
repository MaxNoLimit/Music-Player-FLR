#include <Arduino.h>
#include <Wire.h>
#include <DFRobotDFPlayerMini.h>
#include <LiquidCrystal_I2C.h>
#include <WiFiManager.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <DHTesp.h>
#include <firebase.h>

#define SCL_PIN 22
#define SDA_PIN 21
#define DHT_PIN 18
#define RX2_PIN 16
#define TX2_PIN 17

DFRobotDFPlayerMini myDFPlayer;
LiquidCrystal_I2C lcd(0x27, 16, 2);
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "id.pool.ntp.org", 7 * 3600);
DHTesp dht;

void DfPlayerStart();
void printDetail(uint8_t type, int value);
void lcdPrint();
void lcdPrintMusicPlay();
void lcdTimeAndTempPrint();
void TTUpdate(void *pvParameters);
void historySend();
void onFirebaseStream(FirebaseStream data);
void defaultLoop(void *pvParameters);

int volume = 20;
int play = 1;
int amountOfSong;
float temperature;
String statusDetail;

void setup()
{
  // put your setup code here, to run once:
  Serial2.begin(9600, SERIAL_8N1, RX2_PIN, TX2_PIN);
  Serial.begin(115200);

  dht.setup(DHT_PIN, DHTesp::DHT11);
  pinMode(LED_BUILTIN, OUTPUT);

  lcd.init(SDA_PIN, SCL_PIN);
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Connnecting...");

  WiFiManager wm;
  WiFi.mode(WIFI_STA);
  lcd.setCursor(0, 1);
  lcd.print("Go to portal!");
  wm.autoConnect("MUSIC PLAYER FLR");

  digitalWrite(LED_BUILTIN, HIGH);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Connected!");
  temperature = dht.getTemperature();
  timeClient.begin();
  timeClient.forceUpdate();
  timeClient.update();
  delay(500);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Firebase init!");
  Firebase_Init("data");
  Firebase.RTDB.pushString(&fbdo, "history/userLog", "The user has connected! " + timeClient.getFormattedTime());

  lcdPrint();

  Serial.println();
  Serial.println(F("DFRobot DFPlayer Mini Demo"));
  Serial.println(F("Initializing DFPlayer ... (May take 3~5 seconds)"));

  DfPlayerStart();
  delay(1000);
  amountOfSong = myDFPlayer.readFileCounts();
  Serial.printf("Amount of song: %d\n", amountOfSong);

  lcdPrintMusicPlay();

  String tempString = String(temperature);
  Firebase.RTDB.pushString(&fbdo, "history/musicLog", "Music started! || " + timeClient.getFormattedTime() + " || " + tempString + " 'C");
  myDFPlayer.volume(volume);
  myDFPlayer.play(play);
  xTaskCreatePinnedToCore(TTUpdate, "TTUpdate", 10000, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(defaultLoop, "defaultLoop", 10000, NULL, 0, NULL, 0);
}

void loop()
{
}

void DfPlayerStart()
{
  if (!myDFPlayer.begin(Serial2))
  { // Use softwareSerial to communicate with mp3.
    Serial.println(F("Unable to begin:"));
    Serial.println(F("1.Please recheck the connection!"));
    Serial.println(F("2.Please insert the SD card!"));
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Unable to begin");
    lcd.setCursor(0, 1);
    lcd.print("Insert SD card!");
    while (true)
    {
      // do nothing
      
    }
  }
  Serial.println(F("DFPlayer Mini online."));
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("DFPlayer Mini");
  lcd.setCursor(0, 1);
  lcd.print("online");
}

void printDetail(uint8_t type, int value)
{
  switch (type)
  {
  case TimeOut:
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Time Out!");
    delay(500);
    break;
  case WrongStack:
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Stack Wrong!");
    delay(500);
    break;
  case DFPlayerCardInserted:
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Card Inserted!");
    delay(500);
    break;
  case DFPlayerCardRemoved:
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Card Removed!");
    break;
  case DFPlayerCardOnline:
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Card Online!");
    delay(1000);
    Serial.printf("Amount of song: %d\n", amountOfSong);
    play = myDFPlayer.readCurrentFileNumber();

    myDFPlayer.volume(volume); // Set volume value. From 0 to 30
    myDFPlayer.play(play);

    lcdPrintMusicPlay();
    break;
  case DFPlayerPlayFinished:
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Play Finished!");
    Serial.print(F("Number:"));
    Serial.print(value);
    Serial.println(F(" Play Finished!"));
    delay(500);
    historySend();
    myDFPlayer.next();
    Firebase.RTDB.setInt(&fbdo, "data/next", 0);
    Firebase.RTDB.setInt(&fbdo, "data/pause", 0);
    Firebase.RTDB.setInt(&fbdo, "data/stop", 0);
    Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Next song! || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Next song!");
    delay(500);
    break;
  }
}

void lcdPrint()
{
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.printf("Hello World!");
}

void lcdPrintMusicPlay()
{

  play = myDFPlayer.readCurrentFileNumber();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.printf("Playing music %d", play);

  lcdTimeAndTempPrint();
}

void lcdTimeAndTempPrint()
{
  lcd.setCursor(0, 1);
  lcd.print(timeClient.getFormattedTime());
  lcd.setCursor(5, 1);
  lcd.printf("    %.1f'C", temperature);
}

void historySend()
{
  String tempString = String(temperature);
  Firebase.RTDB.pushString(&fbdo, "history/musicLog", "Music changed! || " + timeClient.getFormattedTime() + " || " + tempString + " 'C");
}

void onFirebaseStream(FirebaseStream data)
{
  Serial.printf("onFirebaseStream: %s %s %s %s\n", data.streamPath().c_str(),
                data.dataPath().c_str(), data.dataType().c_str(), data.stringData().c_str());
  if (data.dataType() == "int")
  {
    int nValue = data.intData();
    if (data.dataPath() == "/next")
    {
      if (nValue == 1)
      {
        myDFPlayer.next();
        Firebase.RTDB.setInt(&fbdo, "data/next", 0);
        Firebase.RTDB.setInt(&fbdo, "data/pause", 0);
        Firebase.RTDB.setInt(&fbdo, "data/stop", 0);
        Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Next song! || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
        historySend();
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Next song!");
        delay(500);
      }
    }
    if (data.dataPath() == "/pause")
    {
      if (nValue == 1)
      {
        myDFPlayer.pause();
        Firebase.RTDB.setInt(&fbdo, "data/play", 0);
        Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Music paused! || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Music paused!");
        delay(500);
      }
    }
    if (data.dataPath() == "/play")
    {
      if (nValue == 1)
      {
        Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Music played! || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
        lcdPrintMusicPlay();
        myDFPlayer.start();
        Firebase.RTDB.setInt(&fbdo, "data/play", 0);
        Firebase.RTDB.setInt(&fbdo, "data/pause", 0);
        Firebase.RTDB.setInt(&fbdo, "data/stop", 0);
      }
    }
    if (data.dataPath() == "/previous")
    {
      if (nValue == 1)
      {
        myDFPlayer.previous();
        Firebase.RTDB.setInt(&fbdo, "data/previous", 0);
        Firebase.RTDB.setInt(&fbdo, "data/pause", 0);
        Firebase.RTDB.setInt(&fbdo, "data/stop", 0);
        Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Previous song! || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
        historySend();
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Previous song!");
        delay(500);
      }
    }
    if (data.dataPath() == "/shuffle")
    {
      if (nValue == 1)
      {
        myDFPlayer.randomAll();
        Firebase.RTDB.setInt(&fbdo, "data/shuffle", 0);
        Firebase.RTDB.setInt(&fbdo, "data/stop", 0);
        Firebase.RTDB.setInt(&fbdo, "data/pause", 0);
        Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Music shuffled! || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
        historySend();
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Music shuffled!");
        delay(500);
      }
    }
    if (data.dataPath() == "/stop")
    {
      if (nValue == 1)
      {
        myDFPlayer.stop();
        Firebase.RTDB.setInt(&fbdo, "data/play", 0);
        Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Music stopped! || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Music stopped!");
      }
    }
    if (data.dataPath() == "/volume")
    {
      myDFPlayer.volume(nValue);
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.printf("Volume: %d", nValue);
      delay(500);
      Firebase.RTDB.pushString(&fbdo, "history/controlLog", "Volume set to " + String(nValue) + " || " + timeClient.getFormattedTime() + " || " + String(temperature) + " 'C");
    }
  }
}

void TTUpdate(void *pvParameters)
{
  while (1)
  {
    temperature = dht.getTemperature();
    timeClient.update();
    lcdPrintMusicPlay();
    vTaskDelay(2000 / portTICK_PERIOD_MS);
  }
}

void defaultLoop(void *pvParameters)
{
  while (1)
  {

    if (myDFPlayer.available())
    {
      printDetail(myDFPlayer.readType(), myDFPlayer.read()); // Print the detail message from DFPlayer to handle different errors and states.
    }
  }
}