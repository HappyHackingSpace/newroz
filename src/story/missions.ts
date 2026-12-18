/** Gezme modundaki görev zinciri. */
export interface Mission {
  landmarkId: string;
  title: string;
  doneMsg: string;
}

export const MISSIONS: Mission[] = [
  { landmarkId: 'demirhane', title: '1/5 · Bakırcılar Çarşısı’nda Deri Ustası ile buluş', doneMsg: 'Deri Ustası sana direnişin sancağı olacak deri önlüğü verdi.' },
  { landmarkId: 'kuyu', title: '2/5 · Urfa Kapı yakınındaki Şahmaran Kuyusu’nu incele', doneMsg: 'Şahmaran fısıldadı: “Ateşin kıvılcımı halkın birliğindedir.”' },
  { landmarkId: 'mardinKapi', title: '3/5 · Mardin Kapı’da toplanan halka haber ver', doneMsg: 'Amed halkı meşalelerini yakıp yürüyüşe hazırlandı.' },
  { landmarkId: 'ickaleKapi', title: '4/5 · İçkale Kapısı’na (Artuklu Kemeri) yaklaşıp gözcülük yap', doneMsg: 'Dêw nöbetçilerinin dikkati dağıldı. Şimdi Keçi Burcu zamanı!' },
  { landmarkId: 'keciBurcu', title: '5/5 · Keçi Burcu’nda Newroz ateşini yak', doneMsg: 'Newroz ateşi yükseldi! Işık Sur İçi’nden Hevsel’e yayıldı.' },
];
