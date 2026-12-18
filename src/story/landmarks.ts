import * as THREE from 'three';
import { BRIDGE_Z, gatePos, HOYUK, ICKALE_GATE, P } from '../world/layout';

export type LandmarkKind = 'yer' | 'kapi' | 'nehir' | 'bahce';

export interface Landmark {
  id: string;
  name: string;
  pos: THREE.Vector3;
  /** Etiketin yüksekliği. */
  labelY: number;
  /** Etkileşim / "buradasın" yarıçapı. */
  r: number;
  kind: LandmarkKind;
  desc: string;
}

const L = (id: string, name: string, pos: THREE.Vector3, labelY: number, r: number, kind: LandmarkKind, desc: string): Landmark => ({ id, name, pos: pos.clone(), labelY, r, kind, desc });

/** Tek kaynak: etiketler, harita, pusula ve görevler bunu kullanır. */
export const LANDMARKS: Landmark[] = [
  // İçkale
  L('ickaleKapi', 'İçkale Kapısı · Artuklu Kemeri', ICKALE_GATE, 14, 9, 'kapi', 'İçkale’ye açılan sivri kemerli kapı. Dêw’ler burada nöbet tutar.'),
  L('ickale', 'Artuklu Sarayı · Dehak', P.saray.clone().setY(HOYUK.h), 28, 18, 'yer', 'Amida Höyük’ün tepesindeki saray. Oyunda Dehak’ın tahtı burada.'),
  L('suleyman', 'Hz. Süleyman Camii', P.suleymanCamii, 40, 18, 'yer', 'Nasuhiye Camii (1155–1160). Yüksek kare minaresi ve İslam’ın ilk dönemlerinden şehitlerin türbesiyle İçkale’nin simgesi.'),
  L('aziz', 'Aziz Giorgis Kilisesi', P.aziz, 18, 12, 'yer', 'İçkale içindeki kubbeli bazalt kilise.'),
  L('adliye', 'Eski Adliye', P.adliye, 19, 14, 'yer', 'İçkale’deki Osmanlı dönemi iki katlı revaklı bina; bugün müze.'),
  // Merkez
  L('dortYol', 'Dört Yol', P.dortYol, 5, 14, 'yer', 'Gazi Caddesi ile Melik Ahmet / Yenikapı caddelerinin kesiştiği meydan.'),
  L('uluCami', 'Ulu Cami', P.uluCami, 38, 26, 'yer', 'Anadolu’nun en eski camilerinden. Kırma çatılı harim, iki katlı ablak revaklı avlu, kare minare.'),
  L('mesudiye', 'Mesudiye Medresesi', P.mesudiye.clone().setX(P.mesudiye.x + 12), 14, 12, 'yer', 'Ulu Cami’ye bitişik Artuklu medresesi (1198).'),
  L('zinciriye', 'Zinciriye Medresesi', P.zinciriye, 14, 10, 'yer', 'Ulu Cami’nin yakınındaki eyvanlı Artuklu medresesi.'),
  L('hasanPasa', 'Hasan Paşa Hanı', P.hasanPasa, 16, 20, 'yer', 'Ulu Cami’nin karşısındaki iki katlı, ablak taşlı kervansaray (1575).'),
  L('demirhane', 'Bakırcılar Çarşısı · Demirhane', P.demirhane, 8, 10, 'yer', 'Kawa’nın örsü ve ocağı; çevresi bakırcı dükkânları.'),
  L('dortAyakli', 'Dört Ayaklı Minare', P.dortAyakli, 26, 10, 'yer', 'Dört bazalt sütun üstünde yükselen minare; Şeyh Mutahhar (Kasım Padişah) Camii’nin.'),
  L('surpGiragos', 'Surp Giragos Kilisesi', P.surpGiragos, 26, 22, 'yer', 'Ortadoğu’nun en büyük Ermeni kiliselerinden; yedi apsisli.'),
  L('meryemAna', 'Meryem Ana Kilisesi', P.meryemAna, 20, 16, 'yer', 'Süryani Ortodoks kilisesi.'),
  L('behramPasa', 'Behram Paşa Camii', P.behramPasa, 34, 16, 'yer', 'Kubbeli, ablak taşlı Osmanlı camisi (1572).'),
  L('fatihPasa', 'Fatih Paşa (Kurşunlu) Camii', P.fatihPasa, 30, 14, 'yer', 'Diyarbakır’daki ilk Osmanlı camisi (1520), kurşun kaplı kubbesiyle.'),
  L('melekAhmet', 'Melek Ahmet Paşa Camii', P.melekAhmet, 28, 12, 'yer', 'Melik Ahmet Caddesi üzerindeki Osmanlı camisi.'),
  L('iskenderPasa', 'İskender Paşa Camii', P.iskenderPasa, 28, 12, 'yer', 'Batı mahallelerindeki kubbeli Osmanlı camisi.'),
  L('nebi', 'Nebi Camii', P.nebiCamii, 26, 12, 'yer', 'Dağ Kapı’daki ablak kare minareli cami.'),
  L('deliller', 'Deliller Hanı', P.deliller, 14, 18, 'yer', 'Mardin Kapı yanında, hacı kafilelerinin konakladığı han (1527).'),
  L('dengbej', 'Dengbêj Evi', P.dengbej, 10, 10, 'yer', 'Dengbêjlerin klamlarını söylediği tarihi ev.'),
  L('cahitSitki', 'Cahit Sıtkı Tarancı Evi', P.cahitSitki, 10, 10, 'yer', 'Şairin doğduğu avlulu bazalt ev; bugün müze.'),
  L('ziyaGokalp', 'Ziya Gökalp Evi', P.ziyaGokalp, 10, 10, 'yer', 'Avlulu bazalt ev; bugün müze.'),
  L('kuyu', 'Şahmaran Kuyusu', P.kuyu, 5, 10, 'yer', 'Urfa Kapı yakınındaki kadim kuyu. (Kurgusal yer)'),
  // Surlar ve kapılar
  L('keciBurcu', 'Keçi Burcu', P.keciBurcu, 24, 16, 'yer', 'Surların en eski burçlarından; yamaçtan Hevsel’e ve Dicle’ye bakar.'),
  L('evliBeden', 'Evli Beden Burcu', P.evliBeden, 24, 16, 'yer', 'Ulu Beden de denir; Artuklu yazıtları ve kabartmaları vardır.'),
  L('yediKardes', 'Yedi Kardeş Burcu', P.yediKardes, 24, 16, 'yer', 'Evli Beden’in yanındaki dev Artuklu burcu (1208).'),
  L('dagKapi', 'Dağ Kapı', gatePos('dagKapi'), 18, 12, 'kapi', 'Kuzey kapısı (Harput Kapı).'),
  L('urfaKapi', 'Urfa Kapı', gatePos('urfaKapi'), 18, 12, 'kapi', 'Batı kapısı; Urfa ve Karacadağ yolu.'),
  L('mardinKapi', 'Mardin Kapı', gatePos('mardinKapi'), 18, 12, 'kapi', 'Güney kapısı; Mezopotamya ovasına açılır.'),
  L('yeniKapi', 'Yeni Kapı', gatePos('yeniKapi'), 18, 12, 'kapi', 'Doğu kapısı (Dicle Kapı); buradan Hevsel’e inilir.'),
  // Dış
  L('hevsel', 'Hevsel Bahçeleri', P.hevsel.clone().setY(-14), 10, 60, 'bahce', 'Surlarla Dicle arasındaki bereketli bahçeler; kavak ve dut koruları.'),
  L('gaziKosku', 'Gazi Köşkü', P.gaziKosku.clone().setY(-14), 16, 22, 'yer', 'Hevsel’deki Akkoyunlu döneminden kalma ablak köşk.'),
  L('dicle', 'Dicle', new THREE.Vector3(360, -15, -120), 4, 30, 'nehir', 'Mezopotamya’nın iki büyük nehrinden biri.'),
  L('kopru', 'On Gözlü Köprü', new THREE.Vector3(345, -5, BRIDGE_Z), 8, 40, 'yer', 'Dicle üzerindeki on gözlü kara bazalt köprü (Mervani dönemi, 1065).'),
  L('kirklar', 'Kırklar Dağı', P.kirklar.clone().setY(26), 6, 40, 'yer', 'Köprünün batısındaki tepe.'),
];

export const landmark = (id: string) => LANDMARKS.find((l) => l.id === id)!;
