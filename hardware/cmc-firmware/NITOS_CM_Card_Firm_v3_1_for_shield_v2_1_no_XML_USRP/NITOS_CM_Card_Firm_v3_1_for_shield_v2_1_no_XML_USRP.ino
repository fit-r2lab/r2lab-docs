
/*
GPL
 
 Software Version:
 Version 3.0
 
 Developed by:
 Giannis Kazdaridis (iokazdarid@gmail.com)
 Stavros Ioannidis (iostvrs@gmail.com)
 Polychronis Symeonidis (posymeon@gmail.com)
 http://nitlab.inf.uth.gr/NITlab/
 
 */

#include <SPI.h>
#include <Ethernet.h>
#include <string.h>
#include <EEPROM.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <Time.h>  
#include <EthernetUdp.h>
#include <OneWire.h>

#define MAX_PARSE_SIZE (32) // the maximum size of a received command
#define OFF_TIMEOUT (8000UL) // the maximum time in ms that the 'off' command tries to switch off the node
#define ON_TIMEOUT (200UL) // the maximum time in ms that the 'on' commands waits for the node to turn on before reporting a failure
#define OFF_THRESHOLD (2.5) // the node is considered to be off when reading below this threshold (max 5v)
#define PERIODIC_CM_RESET (259200000UL) // time in ms after which the board resets itself (259200000 ms is 3 days)
#define PSU_RATIO (0.011827957) //(AREF * (R1+R2) / (1023 * R2))
#define FIRMWARE_VERSION ("3.1 INRIA, FRANCE")
#define HARDWARE_VERSION ("2.1")

/* PIN DEFINITIONS */
#define PIN_RELAY_RESET (7)
#define PIN_RELAY_ONOFF (6)
#define PIN_RELAY_USB (4)
#define PIN_LED_BLUE (2)
#define PIN_LED_RED (3)
#define PIN_PSU_5V (A1)
#define PIN_PSU_12V (A0)
#define PIN_PSU_3V3 (A2)
#define PIN_PHOTO (A4)
#define PIN_MONITOR (A5)
#define PIN_USRP (9)

/* EEPROM STORE POSSITIONS */
#define EEPROM_CMRESET_HANG (32)
#define EEPROM_CMRESET_CMD (33)
#define EEPROM_CMRESET_PERIODIC (34)
#define EEPROM_CMRESET_TOTAL (35)
#define EEPROM_CLEAR_WHEN_NOT_99 (40)


/* TIMER VARIABLES */
boolean timer_on=false; // used to switch off the node
unsigned long timer_millis=0UL;
unsigned long last_off=0UL;

/* SERVER VARIABLES  */
byte mac[] = { 
  0x90, 0xA2, 0xDA, 0x0D, 0xAB, 0x01 };
byte ip[] = {
  10,64,44,124 }; 
EthernetServer server = EthernetServer(80);

/*  SENSOR VARIABLES  */

OneWire ds (5); // the DS18S20 temperature sensor for internal node temperature monitoring           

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

  if (eeprom_read(EEPROM_CLEAR_WHEN_NOT_99) != 99) {
    for (int i=32; i<36; i++) eeprom_write (i, 0);
    eeprom_write (EEPROM_CLEAR_WHEN_NOT_99, 99);
  }

  analogReference (INTERNAL); // set AREF to 1.1v

  // sets relays before anything else to avoid accidental switching apon cm reset
  digitalWrite (PIN_RELAY_RESET, LOW);
  digitalWrite (PIN_RELAY_ONOFF, LOW);
  digitalWrite (PIN_USRP, LOW);

  pinMode (PIN_RELAY_RESET, OUTPUT);
  pinMode (PIN_RELAY_ONOFF, OUTPUT);
  pinMode (PIN_USRP, OUTPUT);

  pinMode (PIN_LED_BLUE, OUTPUT);
  pinMode (PIN_LED_RED, OUTPUT);

  digitalWrite (PIN_LED_BLUE, HIGH); // sets the LED off
  digitalWrite (PIN_LED_RED, LOW); // sets the LED on

  digitalWrite (PIN_RELAY_RESET, LOW); // sets the relay off again
  digitalWrite (PIN_RELAY_ONOFF, LOW); // sets the relay off again
  digitalWrite (PIN_USRP, LOW);

  Serial.begin (9600);
  Serial.println (F("Initializing"));
  //Serial.print (F("Free memory: "));
  //Serial.println (free_memory());
  Serial.flush ();

  Ethernet.begin (mac, ip);
  server.begin ();

  //Indicate with some fast blinkings that CM's operation has started
  for (int i=0; i<10; i++){
    digitalWrite (PIN_LED_BLUE, !digitalRead(PIN_LED_BLUE));
    digitalWrite (PIN_LED_RED, !digitalRead(PIN_LED_RED));
    delay (40);
    digitalWrite (PIN_LED_BLUE, !digitalRead(PIN_LED_BLUE));
    digitalWrite (PIN_LED_RED, !digitalRead(PIN_LED_RED));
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

          Serial.print (F("Command received: "));
          Serial.println (token);

          reply_header (client);

          // Command: no command (empty URL) or state or status
          if (strlen (parsed_text) == 0 || !strcasecmp (token, "state") || !strcasecmp (token, "status")) {
            if (get_voltage (PIN_MONITOR) > OFF_THRESHOLD) client.println (F("on"));
            else client.println (F("off"));
          }

          // Command: favicon.ico (ignoring those requests)
          //else if (!strcasecmp (token, "favicon.ico"));

          // Command: reset
          else if (!strcasecmp (token, "reset")) {
            if (timer_on) client.println (F("cm card busy"));  
            else if (get_voltage (PIN_MONITOR) < OFF_THRESHOLD) client.println (F("node is off"));
            else {
              digitalWrite (PIN_RELAY_RESET, HIGH);
              delay (130);
              digitalWrite (PIN_RELAY_RESET, LOW);
              client.println (F("ok"));            
            }
          }

          // Command: on
          else if (!strcasecmp (token, "on")) {
            if (timer_on || millis() - last_off < 5000UL) client.println (F("cm card busy"));  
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
            client.println (F("USRP is on"));  
          }
          // Command: usrpoff
          else if (!strcasecmp (token, "usrpoff")) {
            digitalWrite (PIN_USRP, LOW); //When PIN is HIGH USB is OFF
            client.println (F("URSP is off")); 
          }

          // Command: usbreset
//          else if (!strcasecmp (token, "usbreset")) {
//            if (timer_on) client.println (F("cm card busy"));  
//            else {
//              digitalWrite (PIN_RELAY_USB, HIGH);
//              delay (1000);
//              digitalWrite (PIN_RELAY_USB, LOW);
//              client.println (F("ok"));
//            }        
//          }

          // Command: light
          else if (!strcasecmp (token, "light")) {
            client.println (get_photo(), 1);
          }

          // Command: psu3v3
          else if (!strcasecmp (token, "psu3v3")) {
            client.println (get_voltage(PIN_PSU_3V3), 2);
          }

          // Command: psu5v
          else if (!strcasecmp (token, "psu5v")) {
            client.println (get_voltage(PIN_PSU_5V), 2);
          }

          // Command: psu12v
          else if (!strcasecmp (token, "psu12v")) {
            client.println (get_voltage(PIN_PSU_12V), 2);
          }
          
          

          // Command: info
          else if (!strcasecmp (token, "info")) {

            client.println (F("laboratory: NITlab"));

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
          }

          // Command: statsreset
          else if (!strcasecmp (token, "statsreset")) {
            if (timer_on) client.println (F("cm card busy"));
            else {
              for (int i=32; i<36; i++) eeprom_write (i, 0);
            }
          }

          // Command: commands
          else if (!strcasecmp (token, "commands")) {
            
            
            client.println (F("           on:  turns the node on, returns 'ok', 'failed' or 'cm card busy'"));
            client.println (F("          off:  initializes the turn-off process, returns 'ok' or 'cm card busy'"));
            client.println (F("        reset:  initializes the reset process, returns 'ok', 'allready off' or 'cm card busy'"));
            client.println (F("        state:  same as 'status' command"));
            client.println (F("       status:  returns the node status 'on' or 'off'"));
            //client.println (F("     usbreset:  resets the external USB device, returns 'ok' or 'cm card busy'"));
            client.println (F("      cmreset:  resets the CM card, returns 'ok' or 'cm card busy'"));
            client.println (F("        stats:  returns the cmreset statistics"));
            client.println (F("   statsreset:  initializes the stats to zero, returns 'ok' or 'cm card busy'"));
            client.println (F("         info:  returns versioning info about the CM card"));
            client.println (F("        light:  returns the light reading"));
            client.println (F("       usrpon:  powers ON the USRP"));
            client.println (F("      usrpoff:  powers OFF the USRP"));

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
    last_off = millis();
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
  digitalWrite (PIN_LED_BLUE, !digitalRead(PIN_LED_BLUE));
  digitalWrite (PIN_LED_RED, !digitalRead(PIN_LED_RED));
  delay (150);
  digitalWrite (PIN_LED_BLUE, !digitalRead(PIN_LED_BLUE));
  digitalWrite (PIN_LED_RED, !digitalRead(PIN_LED_RED));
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




