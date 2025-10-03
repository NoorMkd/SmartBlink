#include <Arduino.h>
#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "FS.h"
#include "LittleFS.h"

#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

#define WIFI_SSID "TOPNET_6738"
#define WIFI_PASSWORD "yp8albc05p"

#define API_KEY "AIzaSyBvQJapz8Cl4W4Zr4fLW9W7msfFrGsmutE"
#define DATABASE_URL "https://smartstore-4de86-default-rtdb.firebaseio.com/"

#define user_email "normkd111@gmail.com"
#define user_pass "123abc..."

// I HAVENT WRITE THIS
#define FORWARD_LIM 20  // wind speed to move forward
#define BACKWARD_LIM 10 // wind speed to move backward

FirebaseData data;     // for communication btwn esp32 and the firebase
FirebaseAuth auth;     // C’est l’objet qui gère l’authentification avec Firebase.
FirebaseConfig config; // l’objet qui contient la configuration de ton projet Firebase.

// put function declarations here:
const int windPin = 34; // entrée ADC
const int rel1 = 18;
const int rel2 = 17;

int windspeedKM = 0;
int windVal = 0;

bool running = false;
bool waitingOff = false;

unsigned long defaultrun = 5000UL;
unsigned long delaystop = 1000UL;
unsigned long actionstart = 0;
unsigned long offStart = 0;

enum MotorState
{
  OFF,
  FORWARD,
  BACKWARD
};
MotorState currentState = OFF;

enum WindAction
{
  NON,
  CLOSED,
  OPENED
};
WindAction lastautoact = NON;

enum ManualCommand
{
  NONE,
  OPEN,
  CLOSE,
  STOP
};
ManualCommand manualCommand = NONE;

void applyState(MotorState state)
{
  switch (state)
  {
  case FORWARD:
    digitalWrite(rel1, LOW);
    digitalWrite(rel2, LOW);
    Firebase.RTDB.setString(&data, "/status/motor", "FORWARD");
    break;

  case BACKWARD:
    digitalWrite(rel1, HIGH);
    digitalWrite(rel2, HIGH);
    Firebase.RTDB.setString(&data, "/status/motor", "BACKWARD");
    break;

  case OFF:
  default:
    digitalWrite(rel1, LOW);
    digitalWrite(rel2, HIGH);
    Firebase.RTDB.setString(&data, "/status/motor", "OFF");

    break;
  }
  currentState = state;
}

void stopmotor()
{
  applyState(OFF);
  running = false;
  // currentState = OFF;
  waitingOff = false;
}

void godirection(MotorState state)
{
  applyState(state);
  actionstart = millis();
  running = true;
  waitingOff = true;
}

void forward()
{
  // 1. If we were going backward, stop first
  if (currentState == BACKWARD)
  {
    stopmotor();
    offStart = millis();
    waitingOff = true;
    return;
  }
  // IF THE current state id off so no need for delay
  else if (currentState == OFF && !running)
  {
    godirection(FORWARD);
    Firebase.RTDB.setString(&data, "/status/motor", "FORWARD");
  }
  // 2. After delay, start moving forward
  // if (waitingOff && !running && (millis() - offStart >= delaystop)) {
  //  godirection(FORWARD);  }

  // 3. Stop au
}
void backward()
{
  // 1. If we were going backward, stop first
  if (currentState == FORWARD)
  {
    stopmotor();
    offStart = millis();
    waitingOff = true;
    currentState = OFF;
    return;
  }
  // IF THE current state id off so no need for delay
  else if (currentState == OFF && !running)
  {
    godirection(BACKWARD);
    Firebase.RTDB.setString(&data, "/status/motor", "BACKWARD");
  }
  // 2. After delay, start moving backward
  // if (waitingOff && !running && (millis() - offStart >= delaystop)) {
  //  godirection(BACKWARD);
  //  }
  // 3. Stop automatically after defaultrun
}

void setup()
{
  Serial.begin(115200);
  pinMode(windPin, INPUT);
  pinMode(rel1, OUTPUT);
  pinMode(rel2, OUTPUT);
  stopmotor();
  if (!LittleFS.begin(true))
  { // true = format if mount fails after formatting if it still like this then say it failed (mount =try to start)
    Serial.println("LittleFS Mount Failed");
  }
  else
  {
    Serial.println("LittleFS Mounted OK");
  }

  WiFi.begin((WIFI_SSID), (WIFI_PASSWORD));
  Serial.print("connecting to internet..");
  while (WiFi.status() != WL_CONNECTED)
  {
    Serial.print(".");
    delay(300);
  }
  Serial.println(" Connected.");
  /* Assign the api key (required) */
  config.api_key = API_KEY;
  /* Assign the RTDB URL (required) */
  config.database_url = DATABASE_URL;

  /* Assign the user sign in credentials */
  auth.user.email = user_email;
  auth.user.password = user_pass;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true); // auto connect to wifi if the connection drops
}

void loop()
{
  if (Firebase.ready())
  {

    windVal = analogRead(windPin); // lecture brute (0–4095)
                                   // Convertir en tension (0–3.3V)
    float voltage = windVal * (3.3f / 4095.0f);
    // Reconvertir en valeur de vent (0–5V → 0–max vitesse)
    float windVoltage = voltage * (5.0 / 3.3f);
    // Convert voltage to wind speed
    windspeedKM = (windVoltage / 5.0) * 252;
    //  Serial.print("Wind Speed km/h :");
    //  Serial.println(windspeedKM);
    Firebase.RTDB.setInt(&data, "/sensor/wind_kmh", windspeedKM);

    if (running && (millis() - actionstart >= defaultrun))
    {
      stopmotor();
    }
    if (Firebase.RTDB.getString(&data, "/commands/motor") )
    {
      if (data.dataType() == "string")
      {
        String cmd = data.stringData();

        if (cmd.length() > 1)
        {
          
          if (cmd == "open" && lastautoact != OPENED)
          {
            Serial.print("Firebase command: ");
            Serial.println(cmd);

            backward();
            lastautoact = OPENED;
            Serial.println("Manual: Open command");
              

            // activate relays to open
          }
          else if (cmd == "close" && lastautoact != CLOSED)
          {
            Serial.print("Firebase command: ");
            Serial.println(cmd);

            forward();
            lastautoact = CLOSED;
            Serial.println("Manual: Close command");
              

            // activate relays to close
          }
          else if (cmd == "stop" && lastautoact != NON)
          {
            Serial.print("Firebase command: ");
            Serial.println(cmd);

            // stop relays
            stopmotor();
            lastautoact = NON;
            Serial.println("Manual: Stop command");
              
          }
          
          // Clear the command so it doesn’t repeat
          Firebase.RTDB.setString(&data, "/commands/motor", "");
        }

        else if (!running )
        {
          Serial.print("Wind Speed km/h :");
          Serial.println(windspeedKM);
          if (windspeedKM >= FORWARD_LIM && lastautoact != CLOSED)
          {
            forward();
            lastautoact = CLOSED;
            Serial.println("Auto:Forward.... Closing store");
          }
          else if (windspeedKM <= BACKWARD_LIM && lastautoact != OPENED)
          {
            backward();
            lastautoact = OPENED;
            Serial.println("Auto:Backward.... Opening store");
          }

          // if (windspeedKM >  BACKWARD_LIM && windspeedKM <  FORWARD_LIM && currentState != OFF)
          // {
          //  stopmotor();
          //  Serial.println("Motor Stopped after run time");
          // }
          // Stop motor after MOTOR_RUN_TIME
        }
      }
    }
  }
  delay(500);
}
