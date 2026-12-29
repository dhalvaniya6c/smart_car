// CAR: LOLIN(WEMOS) D1 mini. Libraries: RF24, WebSockets (Markus Sattler), ArduinoJson 7
#include <ESP8266WiFi.h>
#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <RF24.h>

// TB6612: PWMA, PWMB, STBY, VCC all to 3V3. NRF CE to 3V3.
const uint8_t AIN1=D1,AIN2=D2,BIN1=D3,BIN2=D4,HORN=D0,LED_HEAD=3,LED_TAIL=1;   // 3 = RX pin, 1 = TX pin
const int GEAR[3]={100,140,180};   // 180 of 255 keeps 6V motors safe

RF24 radio(D8,D8);                 // same pin twice: CE is not driven
WebSocketsServer ws(81);
struct Packet{int8_t t,s;uint8_t flags,seq;} rem={0,0,0,0};
struct {int t,b,s,g=1,rev,low,dip,haz,horn;} app;
unsigned long remAt=0,appAt=0,sendAt=0;
bool waitNeutral=false,everLinked=false,radioOk=false;

void motor(uint8_t in1,uint8_t in2,int v){
  analogWrite(in1,v>0?v:0); analogWrite(in2,v<0?-v:0);
}
void brakeMotors(){
  for(uint8_t p:{AIN1,AIN2,BIN1,BIN2}) analogWrite(p,255);
}
void drive(int base,int steer,int lim){    // base -lim..lim, steer -100..100
  int inner=base-(long)base*abs(steer)*15/1000;
  motor(AIN1,AIN2,constrain(steer<0?inner:base,-lim,lim));  // left pair
  motor(BIN1,BIN2,constrain(steer>0?inner:base,-lim,lim));  // right pair
}
void onWs(uint8_t n,WStype_t type,uint8_t *data,size_t len){
  if(type!=WStype_TEXT) return;
  JsonDocument d;
  if(deserializeJson(d,data,len)) return;
  app.t=d["t"]; app.b=d["b"]; app.s=d["s"]; app.g=constrain((int)d["g"],1,3);
  app.rev=d["rev"]; app.low=d["low"]; app.dip=d["dip"]; app.haz=d["haz"]; app.horn=d["horn"];
  appAt=millis();
  if(millis()-sendAt>300){
    sendAt=millis();
    float v=analogRead(A0)*9.2/1023;   // six 100K in series from P+ to A0
    JsonDocument r;
    r["nrf"]=remAt && millis()-remAt<500;
    r["bat"]=constrain((int)((v-6.4)*50),0,100);
    r["p"]=d["p"];
    String out; serializeJson(r,out); ws.sendTXT(n,out);
  }
}
void setup(){
  analogWriteRange(255); analogWriteFreq(1000);
  for(uint8_t p:{AIN1,AIN2,BIN1,BIN2,HORN,LED_HEAD,LED_TAIL}) pinMode(p,OUTPUT);
  radioOk=radio.begin();
  if(radioOk){
    radio.setChannel(80); radio.setDataRate(RF24_250KBPS); radio.setPALevel(RF24_PA_HIGH);
    radio.setPayloadSize(sizeof(Packet));
    radio.openReadingPipe(1,(const uint8_t*)"CAR01"); radio.startListening();
  }
  WiFi.mode(WIFI_STA); WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.config(IPAddress(192,168,4,50),IPAddress(192,168,4,1),IPAddress(255,255,255,0));
  WiFi.begin("SmartCar","12345678");          // same as camera.ino
  ws.begin(); ws.onEvent(onWs);
}
void loop(){
  ws.loop();
  while(radioOk && radio.available()){radio.read(&rem,sizeof(rem)); remAt=millis();}
  unsigned long now=millis();
  bool useRem=remAt && now-remAt<500;
  bool useApp=appAt && now-appAt<500;
  if(useRem||useApp) everLinked=true;
  if(useRem) waitNeutral=true;
  else if(useApp && !app.t) waitNeutral=false;   // app must release pedal first

  bool braking=false;
  if(useRem){
    int base=rem.t*GEAR[2]/100, st=rem.s;
    if(base==0 && st!=0){                        // turn on the spot
      motor(AIN1,AIN2,st*GEAR[1]/100); motor(BIN1,BIN2,-st*GEAR[1]/100);
    } else drive(base,st,GEAR[2]);
  } else if(useApp && app.b){ brakeMotors(); braking=true; }
  else if(useApp && app.t && !waitNeutral){
    int g=GEAR[app.g-1];
    drive(app.rev?-g:g,app.s,g);
  } else drive(0,0,0);

  bool lost=everLinked && !useRem && !useApp;
  bool blink=(now/400)%2;
  bool hz=lost || (useApp && app.haz);
  bool low=(useApp && app.low) || (useRem && (rem.flags&2));
  int head=(useApp && app.dip)?255:(low?70:0);
  int tail=braking?255:(low?40:0);
  if(hz){head=blink?255:0; tail=head;}
  analogWrite(LED_HEAD,head); analogWrite(LED_TAIL,tail);
  digitalWrite(HORN,(useApp && app.horn) || (useRem && (rem.flags&1)));
  delay(2);
}
