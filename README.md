# FreeRTOS Tabanlı Akıllı Güvenlik Radarı ve İzleme Sistemi

Bu proje, Arduino Mega üzerinde FreeRTOS kullanılarak geliştirilmiş, multitasking yürütebilen akıllı bir güvenlik ve donanım izleme sistemidir.

Sistem, donanım sağlığını ve dış tehditleri eşzamanlı olarak denetler, herhangi bir ihlal durumunda kendini kilitler ve doğru şifre girilene kadar motor hareketini durdurarak güvenliği sağlar.


## Özellikler

- **Çoklu Görev Yönetimi:** FreeRTOS kullanılarak 4 farklı Task kendi öncelik sırasına göre CPU'yu bloke etmeden eşzamanlı çalıştırılır.
- **Güvenlik İhlali Tespiti:** HC-SR04 ultrasonik sensör ile çevresel tarama yapılır. Güvenlik sınırının (46 cm) altına inildiğinde sistem kilitlenir.
- **Sistem Sağlığı (Aşırı Isınma) Koruması:** MPU6050 sensörü ile iç sıcaklık sürekli ölçülür. 51°C'nin üzerine çıkıldığında motor donanımını korumak için sistem arıza moduna geçer.
- **Hareketli Radar:** Servo motor, 0-180 derece arasında sürekli tarama yapar. Kilitlenme veya arıza durumunda anında durur.
- **Kullanıcı Arayüzü (HMI):** OLED ekran üzerinden anlık durum (Mesafe, Sıcaklık, Arıza) izlenir. Sistem kilitlendiğinde 4x4 Keypad üzerinden şifre girilerek kilit açılır.

## Kullanılan Donanımlar

- Arduino Mega 2560
- HC-SR04 Ultrasonik Mesafe Sensörü
- MPU6050 (Sıcaklık ve İvmeölçer Sensörü)
- Servo Motor
- 0.96" I2C OLED Ekran (SSD1306)
- 4x4 Membran Keypad

## Sistem Mimarisi (FreeRTOS Tasks)

Projedeki görevler=Tasks, sistemin güvenliğini riske atmamak adına önem sırasına göre önceliklendirilmiştir:

1. **`Task_Safety`** (Öncelik: 4 - En Yüksek): Mesafe sensörünü okur. Tehdit anında sistemi kilitler. İşlemciyi en kısa sürede diğer görevlere bırakır.
2. **`Task_Health`** (Öncelik: 3): MPU6050 üzerinden sıcaklığı okur. Aşırı ısınmada arıza bayrağını kaldırır.
3. **`Task_Motion`** (Öncelik: 2): Güvenlik ve sağlık bayrakları temizse servo motoru hareket ettirir.
4. **`Task_HMI`** (Öncelik: 1 - En Düşük): OLED ekranı günceller ve tuş takımından girilen şifreyi doğrular. Arayüz işlemleri donanım kontrolünü aksatmaması için en düşük önceliğe sahiptir.
