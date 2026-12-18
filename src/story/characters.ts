/** Hikâyedeki karakterlerin verileri. Ayrıntılı anlatım için: docs/HIKAYE.md */

export type CharacterId = 'kawa' | 'deriUstasi' | 'dehak' | 'dew' | 'sahmaran' | 'genc' | 'halk';
export type Role = 'kahraman' | 'canavar' | 'muttefik' | 'halk';
export type ModelKind = 'kawa' | 'deriUstasi' | 'dehak' | 'dew' | 'sahmaran' | 'insan';

export interface CharacterStats {
  hp: number;
  /** Bir vuruşun hasarı. */
  attack: number;
  /** İki vuruş arasındaki süre (saniye). */
  interval: number;
  /** Yürüme hızı (birim/saniye). */
  speed: number;
  /** Vuruş menzili. */
  range: number;
}

export interface CharacterDef {
  id: CharacterId;
  name: string;
  kurmanci: string;
  title: string;
  role: Role;
  description: string;
  model: ModelKind;
  stats: CharacterStats;
  /** Oyun için uyarlanmış ya da yeni eklenmiş karakter mi? */
  uyarlama?: boolean;
}

export const ROLE_LABELS: Record<Role, string> = {
  kahraman: 'Kahraman',
  canavar: 'Canavar',
  muttefik: 'Müttefik',
  halk: 'Halk',
};

export const ROLE_COLORS: Record<Role, string> = {
  kahraman: '#f0a040',
  canavar: '#ff6b5a',
  muttefik: '#2dd4a0',
  halk: '#e8dcc8',
};

export const CHARACTERS: Record<CharacterId, CharacterDef> = {
  kawa: {
    id: 'kawa',
    name: 'Demirci Kawa',
    kurmanci: 'Kawayê Hesinger',
    title: 'Bakırcılar Çarşısı’nın demircisi',
    role: 'kahraman',
    description: 'Siyah-beyaz puşili, kırmızı-altın kuşaklı, kahverengi şalvarlı demirci. Oğullarını Dehak’ın yılanlarına kurban vermiş; çekiciyle zulme son verecek.',
    model: 'kawa',
    stats: { hp: 650, attack: 42, interval: 1.0, speed: 3.4, range: 1.7 },
  },
  deriUstasi: {
    id: 'deriUstasi',
    name: 'Deri Ustası',
    kurmanci: 'Hosteyê Çerm',
    title: 'Çarşı ustası, Kawa’nın yoldaşı',
    role: 'kahraman',
    description: 'Bordo puşili, zeytin yeşili işlemeli yelekli, deri önlüklü usta. Direnişin sancağı olacak deri önlüğü o hazırlar.',
    model: 'deriUstasi',
    stats: { hp: 260, attack: 16, interval: 1.0, speed: 3.3, range: 1.5 },
    uyarlama: true,
  },
  dehak: {
    id: 'dehak',
    name: 'Dehak',
    kurmanci: 'Dehak / Zihak',
    title: 'İçkale’nin yılan omuzlu zalimi',
    role: 'canavar',
    description: 'Omuzlarından iki kara yılan çıkan zalim hükümdar. Yılanları her gün iki gencin beyniyle beslenir.',
    model: 'dehak',
    stats: { hp: 500, attack: 25, interval: 1.3, speed: 1.6, range: 1.9 },
  },
  dew: {
    id: 'dew',
    name: 'Dêw',
    kurmanci: 'Dêw',
    title: 'Dev muhafız',
    role: 'canavar',
    description: 'Boynuzlu, zırhlı, kızıl gözlü devler. Dehak’ın emriyle gençleri İçkale’ye sürüklerler.',
    model: 'dew',
    stats: { hp: 240, attack: 17, interval: 1.4, speed: 2.4, range: 2.4 },
  },
  sahmaran: {
    id: 'sahmaran',
    name: 'Şahmaran',
    kurmanci: 'Şahmaran',
    title: 'Yılanların şahı',
    role: 'muttefik',
    description: 'Belden yukarısı insan, aşağısı yılan olan bilge kraliçe. Sur İçi’ndeki kadim kuyudan çıkar.',
    model: 'sahmaran',
    stats: { hp: 300, attack: 0, interval: 1, speed: 1, range: 1 },
  },
  genc: {
    id: 'genc',
    name: 'Gençler',
    kurmanci: 'Ciwan',
    title: 'Dağlara kaçanlar',
    role: 'halk',
    description: 'Yılanlara kurban edilmekten kurtulup Hevsel’den Toros ve Zagros sırtlarına kaçan gençler.',
    model: 'insan',
    stats: { hp: 60, attack: 0, interval: 1, speed: 4.6, range: 1 },
  },
  halk: {
    id: 'halk',
    name: 'Amed Halkı',
    kurmanci: 'Gelê Amedê',
    title: 'Sur İçi’nin esnafı ve köylüsü',
    role: 'halk',
    description: 'Deri önlük sancağının altında toplanan kadınlar, erkekler, esnaf ve köylüler.',
    model: 'insan',
    stats: { hp: 95, attack: 11, interval: 1.1, speed: 3.1, range: 1.4 },
  },
};
