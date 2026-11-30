
/*
GPL
 
 Software Version:
 Version 2.1 with watchdog and no XML response
 
 Developed by:
 Giannis Kazdaridis (iokazdarid@gmail.com)
 Stavros Ioannidis (iostvrs@gmail.com)
 Polychronis Symeonidis (posymeon@gmail.com)

 
 */

#include <SPI.h>
#include <Ethernet.h>
//#include <Sensirion.h>
#include <string.h>
#include <EEPROM.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <OneWire.h>


#define MAX_PARSE_SIZE (32) // the maximum size of a received command
#define OFF_TIMEOUT (8000UL) // the maximum time in ms that the 'off' command tries to switch off the node
#define ON_TIMEOUT (1000UL) // the maximum time in ms that the 'on' commands waits for the node to turn on before reporting a failure
#define OFF_THRESHOLD (2.5) // the node is considered to be off when reading below this threshold (max 5v)
#define PERIODIC_CM_RESET (259200000UL) // time in ms after which the board resets itself (259200000 ms is 3 days)
#define PSU_RATIO (0.006500489) //(AREF * (R1+R2) / (1023 * R2))

#define FIRMWARE_VERSION ("3.2 INRIA, FRANCE")
#define HARDWARE_VERSION ("1.2")

/* PIN DEFINITIONS */
#define PIN_RELAY_RESET (6)
#define PIN_RELAY_ONOFF (5)
#define PIN_LED_BLUE (3)
#define PIN_LED_RED (2)
#define PIN_LED_CM (7)
#define PIN_PHOTO (A4)
#define PIN_MONITOR (A5)
#define PIN_USRP (9)

/* EEPROM STORE POSSITIONS */
#define EEPROM_CMRESET_HANG (32)
#define EEPROM_CMRESET_CMD (33)
#define EEPROM_CMRESET_PERIODIC (34)
#define EEPROM_CMRESET_TOTAL (35)

/* TIMER VARIABLES */
boolean timer_on=false; // used to switch off the node
unsigned long timer_millis=0;

/* SERVER VARIABLES  */
byte mac[] = { 
  0x90, 0xA2, 0xDA, 0x0F, 0x92, 0x4F };
byte ip[] = {
  10,64,44,124 };
  //10,64,44,192};
EthernetServer server = EthernetServer(80);

/*  SENSOR VARIABLES  */
//float temperature;
//float humidity;
//float dewpoint;
//Sensirion tempSensor = Sensirion (9, 8); // the sht11 temperature and humidity sensor

/* REST VARIABLES */
char parsed_text[MAX_PARSE_SIZE+1]; // used to store the parsed commands
int parsed_ctr=0; // index of the last character parsed in parsed_text array


ISR (WDT_vect) {
  eeprom_write (EEPROM_CMRESET_HANG, eeprom_read (EEPROM_CMRESET_HANG) + 1); // increase the cmreset count
  wdt_reset ();
  wdt_disable ();
  wdt_enable (WDTO_250MS); // enable watchdog timer
  delay (1000);
}


void my_wdt_enable () {
  noInterrupts();
  wdt_reset();
  MCUSR &= ~(1<<WDRF);
  WDTCSR |= (1<<WDCE) | (1<<WDE);
  WDTCSR = (1<<WDP3) | (1<<WDIE); /* 4 seconds */
  interrupts();
}


void setup() {

  eeprom_write (EEPROM_CMRESET_TOTAL, eeprom_read (EEPROM_CMRESET_TOTAL) + 1); // increase the cmreset count           

  //wdt_enable (WDTO_4S); // enable watchdog timer
  my_wdt_enable ();
  wdt_reset ();

  // sets relays before anything else to avoid accidental switching upon cm reset
  digitalWrite (PIN_RELAY_RESET, LOW);
  digitalWrite (PIN_RELAY_ONOFF, LOW);
  digitalWrite (PIN_USRP, LOW);

  pinMode (PIN_RELAY_RESET, OUTPUT);
  pinMode (PIN_RELAY_ONOFF, OUTPUT);
  pinMode (PIN_USRP, OUTPUT);
  pinMode (PIN_LED_CM, OUTPUT);
  pinMode (PIN_LED_BLUE, OUTPUT);
  pinMode (PIN_LED_RED, OUTPUT);

  digitalWrite (PIN_LED_BLUE, HIGH); // sets the LED off
  digitalWrite (PIN_LED_RED, LOW); // sets the LED on

  digitalWrite (PIN_RELAY_RESET, LOW); // sets the relay off again
  digitalWrite (PIN_RELAY_ONOFF, LOW); // sets the relay off again
  digitalWrite (PIN_USRP, LOW);
  //Serial.begin (9600);
  //Serial.print (F("Free memory: "));
  //Serial.println (free_memory());

  Ethernet.begin (mac, ip);
  server.begin ();

  //Indicate with some fast blinkings that CM's operation has started
  for (int i=0; i<10; i++){
    digitalWrite (PIN_LED_CM, HIGH);
    delay (40);
    digitalWrite (PIN_LED_CM, LOW);
    delay (35);
  }
}


void loop() {

  // listen for incoming clients
  EthernetClient client = server.available();

  if (client) {
    int parsing = 0; // is 0 before parsing the command, 1 while parsing the command, 2 after parsing the command

    while (client.connected ()) {

      if (client.available ()) {
        char c = client.read ();

        // before parsing the command token
        if (parsing == 0 && c == '/') {
          parsing = 1;
          continue;
        }

        // parsing the command token
        if (parsing == 1) {
          if (parsed_ctr == MAX_PARSE_SIZE || c == ' ' || c == '\t'){
            parsing = 2;
            parsed_text[parsed_ctr] = '\0';
          }
          else parsed_text[parsed_ctr++] = c;
        }

        // after parsing the command token
        if (parsing == 2) {
          char *token = parsed_text;

          //Serial.print (F("Command received: "));
          //Serial.println (token);

          reply_header (client);

          // Command: no command (empty URL) or state or status
          if (strlen (parsed_text) == 0 || !strcasecmp (token, "state") || !strcasecmp (token, "status")) {
            if (get_voltage (PIN_MONITOR) > OFF_THRESHOLD) client.println (F("on"));
            else client.println (F("off"));
          }

          // Command: favicon.ico (ignoring those requests)
          //else if (!strcasecmp (token, "favicon.ico"));

          // Command: reset or reboot
          else if (!strcasecmp (token, "reset") || !strcasecmp (token, "reboot")) {
            if (timer_on) client.println (F("cm card busy"));  
            else if (get_voltage (PIN_MONITOR) < OFF_THRESHOLD) client.println (F("node is off"));
            else {
              digitalWrite (PIN_RELAY_RESET, HIGH);
              delay (1000);
              digitalWrite (PIN_RELAY_RESET, LOW);
              client.println (F("ok"));            
            }
          }

          // Command: on
          else if (!strcasecmp (token, "on")) {
            if (timer_on) client.println (F("cm card busy"));  
            else if (get_voltage (PIN_MONITOR) > OFF_THRESHOLD) client.println (F("already on"));
            else {                
              digitalWrite (PIN_RELAY_ONOFF, HIGH);
              delay (130);
              digitalWrite (PIN_RELAY_ONOFF, LOW);
              unsigned long m = millis();
              boolean failed = true;
              while (millis() - m < ON_TIMEOUT) {
                if (get_voltage (PIN_MONITOR) > OFF_THRESHOLD) {
                  failed = false;
                  break;
                }
              }
              if(!failed) client.println (F("ok"));
              else client.println (F("failed"));
            }
          }

          // Command: off
          else if (!strcasecmp (token, "off")) {
            if (timer_on) client.println (F("cm card busy"));  
            else if (get_voltage (PIN_MONITOR) < OFF_THRESHOLD) client.println (F("already off"));
            else {
              digitalWrite (PIN_RELAY_ONOFF, HIGH);
              timer_millis = millis();
              timer_on = true;
              client.println (F("ok"));
            }        
          }
          
          // Command: usrpon
          else if (!strcasecmp (token, "usrpon")) {
            digitalWrite (PIN_USRP, HIGH); //When PIN is LOW USB is ON
            client.println (F("USRP is ON"));  
          }
          // Command: usrpoff
          else if (!strcasecmp (token, "usrpoff")) {
            digitalWrite (PIN_USRP, LOW); //When PIN is HIGH USB is OFF
            client.println (F("USRP is OFF")); 
          }
          
          // Command: usrpoff
          else if (!strcasecmp (token, "usrpstatus")) {
            //digitalWrite (PIN_USRP, LOW); //When PIN is HIGH USB is OFF
            if(digitalRead(PIN_USRP) == HIGH)
            {
              client.println (F("USRP STATUS: ON"));
            }
            else
            {
              client.println (F("USRP STATUS: OFF")); 
            }
          }
          
          else if (!strcasecmp (token, "commands")) {
            
            client.print (F("on: "));
            client.println (F("turns the node on"));

            client.print (F("off: "));
            client.println (F("turns the node off (off or closing)"));

            client.print (F("reset: "));
            client.println (F("resets the node (reseted)"));

            client.print (F("state: "));
            client.println (F("the node's state (on or off)"));

            client.print (F("cmreset: "));
            client.println (F("resets the cm card"));

            client.print (F("info: "));
            client.println (F("cm card version information"));

            client.print (F("stats: "));
            client.println (F("cm card statitics"));

            client.print (F("statsreset: "));
            client.println (F("resets the cm card statistics"));

            client.print (F("light: "));
            client.println (F("light intensity"));
            
            client.print (F("usrpon: "));
            client.println (F("powers ON the USRP"));

            client.print (F("usrpoff: "));
            client.println (F("powers OFF the USRP"));

          }

//          // Command: temperature 
//          else if (!strcasecmp (token, "temperature")) {
//            tempSensor.measure (&temperature, &humidity, &dewpoint); 
//            client.println (temperature, 1);
//          }
//
//          // Command: humidity
//          else if (!strcasecmp (token, "humidity")) {
//            tempSensor.measure (&temperature, &humidity, &dewpoint);
//            client.println (humidity, 1);
//          }

          // Command: light
          else if (!strcasecmp (token, "light")) {
            client.println (get_photo(), 1);
          }

          // Command: info
          else if (!strcasecmp (token, "info")) {

            client.print (F("firmware version: "));
            client.println (F(FIRMWARE_VERSION));

            client.print (F("hardware version: "));
            client.println (F(HARDWARE_VERSION));

            client.print (F("ip: "));
            client.print (ip[0]); 
            client.print ("."); 
            client.print (ip[1]); 
            client.print ("."); 
            client.print (ip[2]); 
            client.print ("."); 
            client.println (ip[3]); 

            client.print (F("mac: "));
            if (mac[0] < 0x10) client.print ("0");            
            client.print (mac[0], HEX); 
            client.print (":"); 
            if (mac[1] < 0x10) client.print ("0");
            client.print (mac[1], HEX); 
            client.print (":"); 
            if (mac[2] < 0x10) client.print ("0");
            client.print (mac[2], HEX); 
            client.print (":"); 
            if (mac[3] < 0x10) client.print ("0");
            client.print (mac[3], HEX); 
            client.print (":"); 
            if (mac[4] < 0x10) client.print ("0");
            client.print (mac[4], HEX); 
            client.print (":"); 
            if (mac[5] < 0x10) client.print ("0");
            client.println (mac[5], HEX);
          }

          // Command: cmreset
          else if (!strcasecmp (token, "cmreset")) {
            if (timer_on) client.println (F("cm card busy"));
            else {
              client.println (F("ok"));
              close_connection (client);
              eeprom_write (EEPROM_CMRESET_CMD, eeprom_read (EEPROM_CMRESET_CMD) + 1); // increase the cmreset count           
              wdt_disable ();
              wdt_enable (WDTO_250MS);
              delay (1000);
            }
          }

          // Command: stats
          else if (!strcasecmp (token, "stats")) {
            client.print (F("cmresets hang: "));
            client.println (eeprom_read (EEPROM_CMRESET_HANG));
            client.print (F("cmresets command: "));
            client.println (eeprom_read (EEPROM_CMRESET_CMD));
            client.print (F("cmresets periodic: "));
            client.println (eeprom_read (EEPROM_CMRESET_PERIODIC));
            client.print (F("cmresets hard: "));
            client.println (eeprom_read (EEPROM_CMRESET_TOTAL) - (eeprom_read (EEPROM_CMRESET_HANG) + eeprom_read (EEPROM_CMRESET_CMD) + eeprom_read (EEPROM_CMRESET_PERIODIC)));
            client.print (F("time on: "));
            client.println (millis() / 1000UL);
            client.print (F("monitor voltage: "));
            client.println (get_voltage (PIN_MONITOR), 2);            
          }

          // Command: statsreset
          else if (!strcasecmp (token, "statsreset")) {
            if (timer_on) client.println (F("cm card busy"));
            else {
              for (int i=32; i<36; i++) eeprom_write (i, 0);
              client.println (F("ok"));
            }
          }

          // Command: invalid command
          else {
            client.println (F("invalid command"));
          }

          close_connection (client);
          parsed_ctr = 0;
          break;
        }
      }
    }
  } // end of listening for incoming clients

  // checks if the node is off after receiving the 'off' command
  else if (timer_on && ((millis() - timer_millis < OFF_TIMEOUT && get_voltage (PIN_MONITOR) < OFF_THRESHOLD) || millis() - timer_millis >= OFF_TIMEOUT)) {
    timer_on = false;
    digitalWrite (PIN_RELAY_ONOFF, LOW);
  }

  // for periodic board self-reseting
  else if (!timer_on && millis() >= PERIODIC_CM_RESET) { //avoid reseting when timer is on
    eeprom_write (EEPROM_CMRESET_PERIODIC, eeprom_read (EEPROM_CMRESET_PERIODIC) + 1); // increase the cmreset count           
    wdt_disable ();
    wdt_enable (WDTO_250MS);
    delay (1000);
  }

  node_status_led_set(); 
  wdt_reset (); // reset watchdog  
  delay(1); // disable delays to avoid serial buffer overflows and data loss
} // loop


// set the status indication led red or blue regarding to the node being off or on
void node_status_led_set(){

  //front panel led configuration, red or blue led
  if (get_voltage (PIN_MONITOR) > OFF_THRESHOLD){
    digitalWrite (PIN_LED_RED, HIGH);   // sets the LED off
    digitalWrite (PIN_LED_BLUE, LOW);   // sets the LED on
  }
  else {
    digitalWrite (PIN_LED_BLUE, HIGH);   // sets the LED off
    digitalWrite (PIN_LED_RED, LOW);   // sets the LED on
  }
}


//sends the response header
void reply_header (EthernetClient client) {
  client.println (F("HTTP/1.1 200 OK"));
  client.println (F("Content-Type: text/html"));
  client.println ();
}


void close_connection (EthernetClient client) {
  // give the web browser time to receive the data
  delay(1);
  // close the connection:
  if(client) client.stop();
  if(client) client.flush();

  //Indicate with a single blink that a new commmand has been proccessed
  digitalWrite(PIN_LED_CM, HIGH); // sets the LED on
  for (int i=0; i<10; i++) {
    delay(1);
  }
  digitalWrite(PIN_LED_CM, LOW); // sets the LED off
}

// returns the value of the light intensity sensor
float get_photo () {
  float sum_photo = 0;
  for (int i = 0; i < 40; i++) {
    sum_photo += analogRead (PIN_PHOTO);
  }
  return ((float) map(sum_photo/40, 0, 1023, 0, 10000) / 100.0);
}


float get_voltage (int pin) {
  float sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead (pin);
  }
  return (PSU_RATIO * sum/10.0);
}


void error_flash_led () {
  for (int i=0; i<20; i++) {
    digitalWrite (PIN_LED_RED, HIGH);   // sets the LED off
    digitalWrite (PIN_LED_BLUE, LOW);   // sets the LED on
    delay (100);
    digitalWrite (PIN_LED_BLUE, HIGH);   // sets the LED off
    digitalWrite (PIN_LED_RED, LOW);   // sets the LED on
    delay (100);
  }
}


/////////////////////
/*      TOOLS      */
/////////////////////


// Writes a 2-byte unsigned int to a specified address in the EEPROM memory. Address 0 is bytes [0-1], address 1 is bytes [2-3] etc.
void eeprom_write (int addr, unsigned int val) {
  EEPROM.write ((addr * 2), (val >> 0) & 0xFF);
  EEPROM.write ((addr * 2) + 1, (val >> 8) & 0xFF);
}


// Reads a 2-byte unsigned int value from the specified address in the EEPROM memory
unsigned int eeprom_read (int addr) {
  return ((EEPROM.read (addr * 2) << 0) & 0xFF) + ((EEPROM.read ((addr * 2) + 1) << 8) & 0xFF00);
}


// variables created by the build process when compiling the sketch
/*extern int __bss_end;
 extern void *__brkval;
 
 // function to return the amount of free RAM
 int free_memory () {
 int freeValue;
 if((int)__brkval == 0)
 freeValue = ((int)&freeValue) - ((int)&__bss_end);
 else
 freeValue = ((int)&freeValue) - ((int)__brkval);
 
 return freeValue;
 }*/










