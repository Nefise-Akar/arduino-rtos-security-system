#include <Arduino_FreeRTOS.h>      // OS
#include <Servo.h>                 // robot kolu servo
#include <Wire.h>                  // ekran ve ısı sensörü için iletişim kanalı
#include <Adafruit_GFX.h>          // ekrana yazı çizme aracı
#include <Adafruit_SSD1306.h>      // ekranın kendi sürücüsü
#include <Adafruit_MPU6050.h>      // ısı sensöru
#include <Adafruit_Sensor.h>       // genel sensör altyapısı
#include <Keypad.h>                // tuş takımı


#define RESET_PASSWORD "1031"      // sifrem
#define DISTANCE_THRESHOLD 46      // güvenlik sınırı 
#define TEMP_LIMIT 51.0            // motor yanma sınırı 

#define TRIG_PIN 7                 // sensörün ses gönderme pini
#define ECHO_PIN 6                 // sensörün yankı duyma pini
#define SERVO_PIN 9                // robot kolun kontrol pini
// volatile kelimesi bu değişkenin her an başka bir görev tarafından değiştirilebileceğini Arduino'ya söyler.
volatile bool isLocked = false;    // Biri yaklaşırsa true yani kilitli olacak
volatile bool isEmergency = false; // Motor yanacak kadar ısınırsa true yani arıza olacak

// Ekranda göstermek için sensörlerden okuduğumuz anlık değerleri hafızada tutacağımız yerler
volatile float currentDistance = 0;
volatile float currentTemp = 0.0;

Servo myServo;                     // myServo adında bir robot kol oluşturduk
Adafruit_MPU6050 mpu;              // mpu adında bir ısı sensörü oluşturduk

// OLED ekkran ayarları:Genişlik 128Yükseklik 64 piksel
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const byte ROWS = 4; // 4 Satır keypad ayarları
const byte COLS = 4; // 4 Sütun
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {22, 24, 26, 28}; 
byte colPins[COLS] = {30, 32, 34, 36};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);//keypad nesnesi

// tuş takımından şifre girerken bastığımız tuşları sırayla yan yana dizeceğimiz hafıza bufferı
char inputBuffer[5] = ""; 
byte bufferIndex = 0; // Şifrenin kaçıncı hanesinde olduğumuzu tutar
//******************************************
void Task_Safety(void *pvParameters);
void Task_Health(void *pvParameters);
void Task_Motion(void *pvParameters);
void Task_HMI(void *pvParameters);
//******************************************
void setup() {
  Serial.begin(9600); // seri haberleşme başladı
  
  // ultrasonik sensörün bağlantıları
  pinMode(TRIG_PIN, OUTPUT); // Ses dalgası gönderen pin 
  pinMode(ECHO_PIN, INPUT);  // Yansıyan sesi duyan pin 
  
  //servor ayarları
  myServo.attach(SERVO_PIN); 
  myServo.write(0);  //sistem açılınca motor 0 derecede dursun
  
  // OLED ekranı başlatma
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    Serial.println(F("OLED calismadi")); 
    for(;;); // ekran bozuksa sistemi sonsuz döngüye sokup tamamen durdur
  }
  display.clearDisplay(); // ekranı temizle
  display.display();
  
  // ısı sensörünü başlatma
  if (!mpu.begin()) { 
    Serial.println("MPU6050 calismadi"); 
    for(;;); // Sensör bozuksa sistemi tamamen durdur
  }
  
  // onceliğine göre hafızaya atıyoruz
  xTaskCreate(Task_Safety, "Safety", 256, NULL, 4, NULL);
  xTaskCreate(Task_Health, "Health", 512, NULL, 3, NULL); 
  xTaskCreate(Task_Motion, "Motion", 256, NULL, 2, NULL); 
  xTaskCreate(Task_HMI,    "HMI",    512, NULL, 1, NULL); 
}

void loop() {
  // freertos zamanlayıcısı görevleri kendi yönettiği için burası boş kalıyor
}

// Mesafe okumayı kolaylaştırmak için küçük bir yardımcı fonksiyon
// Bu fonksiyon ses dalgasını yollar, duyar ve santimetreye çevirip bize verir.
//bilgi:Trig pini = Ağız gibi insan kulağının duyamayacağı kadar ince yani ultrasonik bir ses dalgası bağırıyoruz.
//Echo Pini = Kulak gibi carpan sesin geri dönüşünü dinliyoruz.
long getDistance() {
  digitalWrite(TRIG_PIN, LOW);     
  delayMicroseconds(2);            
  digitalWrite(TRIG_PIN, HIGH);    // 10 mikrosaniye boyunca ses gönder
  delayMicroseconds(10);           
  digitalWrite(TRIG_PIN, LOW);     // sesi kapat
  long duration = pulseIn(ECHO_PIN, HIGH); // kulağımıza Kronometreyi başlat ve kendi bağırdığımız sesin bir engele çarpıp geri gelmesini bekle Ses geri geldiğinde kronometreyi durdurup bize süreyi mikrosaniye cinsinden ver
  return duration * 0.034 / 2;     // Sesin havada ilerleme hızı saniyede yaklaşık 340 metredir mikrosaniye ve santimetreye çevirirsek ses havada 1 mikrosaniyede 0.034 santimetre yol alır
  //kronometredeki süreyi bu hızla çarpıyoruz ama bulduğumuz sonuç sesin gidişdönüş toplam yoludur biz sadece aradaki mesafeyi istediğimiz için sonucu ikiye bölüyoruz
} 
//**************************************************************************************************
void Task_Safety(void *pvParameters) {
  (void) pvParameters;             // FreeRTOS'un kullanmadığımız parametre için uyarı vermesini engeller
  
  for(;;) {                        // Görev sürekli çalışsın diye sonsuz döngü
    long dist = getDistance();     // Sensörden anlık mesafeyi cm cinsinden al
    currentDistance = dist;        // Ekranda göstermek için globale yaz
    Serial.println(currentDistance);
    // mesafe sıfırdan büyükse ve bizim sınırımız olan 46 cm'nin altındaysa ihlal
    if (dist > 0 && dist < DISTANCE_THRESHOLD) {
      isLocked = true;             // sistemi güvenlik kilidi moduna al
    }
    
    // işlemciyi diğer görevlere bırak
    vTaskDelay(50 / portTICK_PERIOD_MS);//FreeRTOS kütüphanesiyle birlikte gelen ve sistemin donmasını engeller  her görevin kendi zaman diliminde kimseyi engellemeden çalışmasını sağlar
    //bu komuttaki işçi işlemciye Benim 50ms boyunca yapacak bir işim yoksen git daha düşük öncelikli işçilerebak
  }
}
void Task_Health(void *pvParameters) {
  (void) pvParameters;             
  sensors_event_t a, g, temp;      // Adafruit kütüphanesinin ivmejiroskop ve sıcaklık kutuları
  
  for(;;) {                        
    mpu.getEvent(&a, &g, &temp);   // Bütün verilerini bana verir
    currentTemp = temp.temperature;// Sadece sıcaklığı globale yazıyoruz
    //51 den büyükse
    if (currentTemp > TEMP_LIMIT) {
      isEmergency = true;          //fault modu
    } 
    vTaskDelay(200 / portTICK_PERIOD_MS); 
  }
}
void Task_Motion(void *pvParameters) {
  (void) pvParameters;             
  int angle = 0;                   // şu an baktığı açı
  int step = 5;                    // her adımda kaç derece dönecek
  
  for(;;) {                         
    // Güvenlik kilidi YOKSA ve Arıza YOKSA çalışır
    if (!isLocked && !isEmergency) {
      angle += step;               // Açıyı 5 derece artır veya azalt
      if (angle >= 180 || angle <= 0) { // Kol 180'e veya 0'a dayandıysa
        step = -step;              // Yönünü tersine çevir 
      }
      myServo.write(angle);        // Yeni açıyı motora ilet
    }
    vTaskDelay(30 / portTICK_PERIOD_MS); 
  }
}
// ekrana hata mesajını 2 saniye basmak için yardımcı değişkenler
bool showingError = false;         
int errorTimer = 0;                

void Task_HMI(void *pvParameters) {
  (void) pvParameters;             
  
  for(;;) {                        
    char key = keypad.getKey();    // tuş takımına basılmış mı diye bak
    if (key) {
      // Girilen tuş bir rakamsa ve henüz 4 hane dolmadıysa:
      if (key >= '0' && key <= '9' && bufferIndex < 4) {
        inputBuffer[bufferIndex++] = key; // Rakamı listeye ekle
        inputBuffer[bufferIndex] = '\0';  // Listenin sonunu kapat
      }
      else if (key == '*') {
        if (bufferIndex > 0) {
          bufferIndex--;                  // Bir adım geri git
          inputBuffer[bufferIndex] = '\0';// Son rakamı sil
        }
      }
      else if (key == '#') {
        // Girilen şifre 1031 ile aynıysa:
        if (strcmp(inputBuffer, RESET_PASSWORD) == 0) {
          // Şifre doğru ama motor hala 51 derecenin üstündeyse kilitleri açmıyoruz
          if (currentTemp <= TEMP_LIMIT) {
            isLocked = false;             // Güvenlik bayrağını indir
            isEmergency = false;          // Arıza bayrağını indir
          }
          bufferIndex = 0;                // Şifre listesini sıfırla
          inputBuffer[0] = '\0';          
        } else {
          // Şifre yanlışsa ekranda 2 saniye hata göstergesini başlat
          showingError = true;            
          errorTimer = 20;                // 20 x 100ms = 2000ms 
          bufferIndex = 0;                // Hatalı şifreyi hemen temizle
          inputBuffer[0] = '\0';          
        }
      }
    }
    
    display.clearDisplay();               // Ekranı komple sil
    display.setCursor(0, 0);              // Yazmaya en üst köşeden başla
    display.setTextColor(SSD1306_WHITE);  // Yazı rengi beyaz olsun
    
    // Şifre Yanlışsa
    if (showingError) {
      display.setTextSize(2);           
      display.setCursor(10, 20);          
      display.print("HATALI");            
      display.setCursor(10, 40);          
      display.print(" SIFRE");            
      errorTimer--;                       // Sayacı her turda bir azalt
      if (errorTimer <= 0) showingError = false; // Süre bittiyse normal ekrana dön
    }
    //Motor Çok Isındıysa
    else if (isEmergency) {
      display.setTextSize(1);             
      display.println( "ARIZA: MOTOR SICAK"); 
      display.println();                  
      display.println("Soguma Bekleniyor");       
      display.print("Sicaklik: ");            
      display.print(currentTemp, 1);      
      display.println(" C");              
      display.print("Sifre Giriniz: ");   
      display.println(inputBuffer);       // Bastığı tuşları ekranda göster
    }
    //Biri Motora Çok Yaklaştıysa 
    else if (isLocked) {
      display.setTextSize(1);             
      // Yanıp sönme efekti 
      if ((millis() / 500) % 2 == 0) {
        display.println("GUVENLIK IHLAL"); 
      } else {
        display.println("                      "); 
      }
      display.println();                  
      display.println("Sifre Giriniz:");  
      display.println(inputBuffer);       
    }
    // Her Şey Yolunda
    else {
      display.setTextSize(1);             
      display.println("DURUM: AKTIF");    
      display.print("Mesafe: ");          
      display.print((int)currentDistance);
      display.println("cm");              
      display.print("Isi: ");             
      display.print(currentTemp, 1);      
      display.println(" C");  
      display.print("Tus Girisi: ");   
      display.println(inputBuffer);             
    }
    
    display.display(); // ekrana yansıt
    vTaskDelay(100 / portTICK_PERIOD_MS); 
  }
}