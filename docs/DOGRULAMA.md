# Tarihsel İçerik Doğrulama Süreci

Newroz gerçek bir şehri ve yaşayan bir kültürü anlatıyor. Yanlış bir tarih, uydurma bir yazıt ya da yanlış yere konmuş bir yapı oyuncunun güvenini zedeler.
Bu belge, oyuna giren her yapı, karakter, efsane ve olayın **nereden geldiğini** nasıl yazacağımızı ve nasıl kontrol edeceğimizi anlatır.

Kısa hâli: **Her tarihsel öğenin bir kaynağı olur. Oyun için değiştirdiğimiz her şeyi açıkça "uyarlama" diye yazarız.**

## Neler bu sürece girer?

- **Yapılar ve mekânlar:** surlar, kapılar, burçlar, camiler, kiliseler, hanlar, evler, köprüler, bahçeler
- **Karakterler:** tarihsel kişiler, efsane ve destan kahramanları, mitolojik varlıklar
- **Olaylar:** savaşlar, kuşatmalar, bayramlar, tarihler
- **Gündelik hayat:** kıyafet, takı, yemek, meslek, müzik, oyunlar
- **Dil:** Kurmancî, Türkçe ve İngilizce adlar ile yazıtlar

Tamamen kurgusal bir öğe (örneğin oyun için yazılmış bir yan karakter) da bu sürece girer: kaynağı yoktur ama **kurgusal olduğu yazılır.**

## Doğrulama durumları

[docs/HIKAYE.md](HIKAYE.md) içindeki her yer ve karakter şu üç durumdan biriyle işaretlenir:

| Etiket | Anlamı | Ne gerekir? |
| --- | --- | --- |
| ✅ **doğrulandı** | Öğe, oyunda anlatıldığı biçimiyle kaynakta geçiyor. | En az bir güvenilir kaynak, belgede künyesiyle yazılı. |
| ❓ **doğrulanmadı** | Öğe gerçek olabilir ama kaynağı henüz belgede yok ya da kontrol edilmedi. | Kaynak bulunana kadar bu etiketle kalır. Yeni içerik bu etiketle girebilir. |
| 🎭 **uyarlama** | Öğe oyun için değiştirildi, eklendi ya da tamamen kurgusal. | Neyin değiştiği ve özgün anlatının ne dediği bir cümleyle yazılır. |

Bir öğenin bir kısmı gerçek, bir kısmı uyarlama olabilir. Örneğin El-Cezerî'nin Fil Saati kaynakta gerçekten anlatılır (✅), ama İçkale'de durması oyun uyarlamasıdır (🎭). Böyle durumlarda iki etiket birlikte yazılır ve hangi kısmın hangisi olduğu açıklanır.

## Ne kaynak sayılır?

Güvenilirden daha az güvenilire doğru:

1. **Birincil kaynaklar:** yazıtlar ve kitabeler, arşiv belgeleri, el yazmaları, kazı raporları, tarihsel eserlerin kendisi (*Şehname*, *Şerefname* gibi)
2. **Akademik yayınlar:** hakemli makaleler, üniversite yayınları, uzman yazarların kitapları
3. **Kurum kayıtları:** UNESCO, Kültür ve Turizm Bakanlığı, müzeler, belediyelerin kültür envanterleri, vakıf kayıtları
4. **Derlemeler:** dengbêj kayıtları, sözlü tarih ve halk anlatısı derlemeleri (derleyen, yer ve yıl belli olmalı)
5. **Ansiklopediler ve genel kaynaklar:** başlangıç için kullanılabilir. Mümkünse oradaki kaynağın kendisine gidilir.

Kaynak **sayılmayanlar:** kaynağı belirtilmemiş blog yazıları ve sosyal medya paylaşımları, başka oyunlar ve diziler, "herkes böyle bilir" türü anlatımlar.

Halk anlatılarının yöreden yöreye değişen birçok çeşitlemesi vardır. Bunlar birbirini yalanlamaz. Hangi çeşitlemeyi kullandığımızı ve nerede derlendiğini yazmamız yeterli.

## Kaynak nasıl yazılır?

Kaynak, öğenin yanına ya da [docs/HIKAYE.md](HIKAYE.md) içindeki **Kaynaklar ve Uyarlamalar** bölümüne yazılır. Okuyan biri kaynağı bulabilmeli:

- **Kitap:** Yazar, *Eserin adı*, yayınevi, yıl, sayfa. Örnek: Şerefxanê Bedlîsî, *Şerefname*, 1597.
- **Makale:** Yazar, "Makalenin adı", *Dergi*, cilt/sayı, yıl, sayfa.
- **Web:** Kurum, "Sayfa başlığı", bağlantı, erişim tarihi.
- **Sözlü kaynak:** Anlatan ya da derleyen, yer, yıl. Anlatan kişinin izni yoksa adı yazılmaz.

Bağlantılar zamanla ölür. Mümkünse künyeyi de yazalım, yalnızca link bırakmayalım.

## Katkı adımları

### Yeni bir tarihsel öğe eklerken

1. Öğeyi [docs/HIKAYE.md](HIKAYE.md) dosyasındaki **Doğrulama durumu** tablosuna ekle ve bir etiket seç.
2. Kaynağın varsa künyesini yaz ve etiketi ✅ yap. Yoksa ❓ bırak. İçerik kaynaksız da girebilir, ama ❓ etiketiyle.
3. Oyun için değiştirdiğin bir şey varsa 🎭 etiketini ekle ve neyi neden değiştirdiğini bir cümleyle yaz.
4. Kutsal sayılan bir figüre ya da ibadethaneye dokunuyorsa [hassasiyet rehberine](HASSASIYET.md) uy: kutsal figürler canavar ya da kötü karakter yapılmaz.
5. PR açıklamasında hangi öğeyi eklediğini ve kaynağını kısaca yaz.

### Bir hatayı düzeltirken

- Kaynakla birlikte bir [tarihsel içerik issue'su](https://github.com/HappyHackingSpace/newroz/issues/new?template=tarihsel-icerik.yml) aç ya da doğrudan PR gönder.
- İki kaynak birbiriyle çelişiyorsa ikisini de yaz. Hangisini kullandığımızı ve nedenini notta belirt.

### Bir öğeyi doğrularken

- ❓ etiketli bir öğenin kaynağını bulduysan künyeyi ekle ve etiketi ✅ yap. Bu, kod bilmeden verilebilecek en değerli katkılardan biridir.
- Kaynak öğenin oyundaki hâlini doğrulamıyorsa etiketi 🎭 yap ve farkı yaz.

## İnceleme ve onay

- `docs/HIKAYE.md` ve `Veri/hikaye.json` dosyalarına dokunan PR'lar [CODEOWNERS](../.github/CODEOWNERS) ile hikâye sorumlularına otomatik olarak inceleme için gönderilir.
- İnceleyen kişi şunlara bakar:
  - Her yeni öğenin bir etiketi var mı?
  - ✅ etiketli öğelerin kaynağı yazılı ve bulunabilir mi?
  - Uyarlamalar açıkça belirtilmiş mi?
  - [Hassasiyet rehberine](HASSASIYET.md) uyuluyor mu?
- Emin olunamayan konular [yaşayan belge #70](https://github.com/HappyHackingSpace/newroz/issues/70) üzerinden toplulukla konuşulur.

## Tarih danışmanları

Kendi okumalarımız her şeye yetmez. Diyarbakır tarihi, Kürt halk edebiyatı, Ermeni ve Süryani kültürü, Artuklu dönemi ve antik Amida konularında bilgisi olan **gönüllü danışmanlar** arıyoruz.

- Danışmanlar içerik PR'larını okuyup görüş bildirir. Onayları CODEOWNERS ile istenir.
- Danışmanların adı (izin verirlerse) bu bölüme ve oyunun jeneriğine yazılır.
- Yerel tarihçiler, üniversitelerin tarih ve dil bölümleri, müzeler ve kültür dernekleri ile iletişime geçmek isteyenler bunu #70'te duyurabilir.
- Danışman olmak istersen [#70](https://github.com/HappyHackingSpace/newroz/issues/70)'e yaz ya da bir issue aç.

Danışman bulunana kadar içerik PR'larını proje sorumluları inceler.

| Danışman | Alan | İletişim |
| --- | --- | --- |
| *Henüz yok, sen olabilirsin* | | |
