import * as THREE from 'three';
import { Battle } from '../characters/Battle';
import type { Actor } from '../characters/Actor';
import { ease } from '../util';
import { gatePos, ICKALE_GATE, P, ROAD_EW, ROAD_ICKALE } from '../world/layout';
import { heightAt } from '../world/Nature';
import type { Lighting } from '../world/SkySystem';
import type { Chapter, Shot, StoryContext } from './StoryDirector';

/**
 * Sekiz bölüm. Her bölüm sahneyi sıfırdan kurar (enter), karakterlere ne
 * yapacaklarını söyler (update) ve kamerayı yönetir (shot). Böylece istenen
 * bölüme doğrudan atlanabilir. Hikâyenin kendisi: docs/HIKAYE.md
 */

const v = (x: number, y: number, z: number) => new THREE.Vector3(x, y, z);
const g = (x: number, z: number) => new THREE.Vector3(x, 0, z);
const follow = (a: Actor, off: THREE.Vector3, look = v(0, 1.4, 0)): Shot => ({
  pos: a.position.clone().add(off),
  look: a.position.clone().add(look),
});

// --- Işık ayarları ---
const L = (o: Partial<Lighting>): Lighting => ({
  sunElevation: 12,
  sunAzimuth: 250,
  turbidity: 5,
  rayleigh: 1.5,
  exposure: 0.5,
  keyColor: 0xffd2a0,
  keyIntensity: 2.6,
  hemiSky: 0xbfd0ff,
  hemiGround: 0x6b5238,
  hemiIntensity: 0.35,
  fogColor: 0xd2bc9c,
  fogDensity: 0.00055,
  stars: 0,
  lamps: 0.15,
  ...o,
});
export const LIGHT_DAY = L({});
const NIGHT = L({
  sunElevation: -7,
  sunAzimuth: 70,
  exposure: 1.25,
  keyColor: 0x8a9ccc,
  keyIntensity: 0.6,
  hemiSky: 0x56608a,
  hemiGround: 0x1a1412,
  hemiIntensity: 0.36,
  fogColor: 0x161622,
  fogDensity: 0.0013,
  stars: 0.9,
  lamps: 1,
});

// --- Sahne kurulumu ---

const GATE = ICKALE_GATE;
const ROAD_X = ROAD_ICKALE.from.x;
const EWZ = (x: number) => ROAD_EW.from.z + ((ROAD_EW.to.z - ROAD_EW.from.z) * (x - ROAD_EW.from.x)) / (ROAD_EW.to.x - ROAD_EW.from.x);
const YENI = gatePos('yeniKapi');
/** Kamera noktası: zemin yüksekliğinin üstünde. */
const cam = (x: number, up: number, z: number) => v(x, heightAt(x, z) + up, z);

const PEOPLE_HOME = Array.from({ length: 18 }, (_, i) => {
  let z = -120 + i * 15;
  if (Math.abs(z - P.dortYol.z) < 10) z += 16;
  return g(i % 2 ? -4.2 : 4.2, z);
});
const DEHAK_SPOT = g(P.sarayOnu.x, P.sarayOnu.z - 2);
const DEW_GUARD = [g(DEHAK_SPOT.x - 8, DEHAK_SPOT.z - 2), g(DEHAK_SPOT.x + 8, DEHAK_SPOT.z - 2), g(GATE.x - 4.5, GATE.z + 6.5), g(GATE.x + 4.5, GATE.z + 6.5)];
const KAWA_FORGE = g(P.ors.x - 1.1, P.ors.z);
const USTA_FORGE = g(P.demirhane.x + 3.9, P.demirhane.z + 0.6);

/** Herkesi varsayılan yerine koyar; bölümler bunun üstüne kurulur. */
function stage(ctx: StoryContext): void {
  const { cast, world } = ctx;
  cast.all.forEach((a) => a.reset(g(0, 0), 0));
  cast.kawa.reset(KAWA_FORGE, Math.PI / 2);
  cast.kawa.onStrike = null;
  cast.usta.reset(USTA_FORGE, -Math.PI / 2);
  cast.dehak.reset(DEHAK_SPOT, 0);
  cast.dews.forEach((d, i) => d.reset(DEW_GUARD[i], 0));
  cast.sahmaran.reset(P.kuyu.clone().setY(-4), Math.PI / 2);
  cast.sahmaran.root.visible = false;
  cast.youths.forEach((y) => (y.root.visible = false));
  cast.people.forEach((p, i) => p.reset(PEOPLE_HOME[i], i % 2 ? Math.PI / 2 : -Math.PI / 2));
  world.setBraziers(true);
  world.newrozFires.forEach((f) => f.setLit(false, true));
  world.mystic = 0;
  world.forgeActive = 0;
  ctx.audio.setFire(0);
}

/** Halkın çarşıda dolaşması (ortam hayatı). */
function wander(ctx: StoryContext, dt: number): void {
  ctx.cast.people.forEach((p, i) => {
    if (p.isMoving || !p.alive) return;
    const key = `w${i}`;
    ctx.vars[key] = (ctx.vars[key] ?? Math.random() * 4) - dt;
    if (ctx.vars[key] > 0) return;
    ctx.vars[key] = 3 + Math.random() * 6;
    const home = PEOPLE_HOME[i];
    p.speedMul = 0.45;
    p.moveTo(g(home.x + (Math.random() - 0.5) * 2, home.z + (Math.random() - 0.5) * 12));
  });
}

export const CHAPTERS: Chapter[] = [
  {
    title: 'Amed · Sur İçi',
    cast: ['kawa', 'deriUstasi'],
    lighting: LIGHT_DAY,
    lines: [
      'Dicle’nin kıyısındaki kara bir bazalt yaylada Amed, bugünkü Diyarbakır yükselirdi. Kara bazalt surların kuzeydoğusunda İçkale ve Hz. Süleyman Camii’nin minaresi, ortada Ulu Cami, doğusunda yamaçtan inilen Hevsel Bahçeleri uzanırdı.',
    ],
    enter: (ctx) => stage(ctx),
    update: wander,
    shot: (ctx) => {
      const a = 2.25 + ctx.t * 0.03;
      return { pos: v(Math.sin(a) * 470 + 40, 210, Math.cos(a) * 470), look: v(40, -10, -10) };
    },
  },
  {
    title: 'Dehak’ın Zulmü',
    cast: ['dehak', 'dew', 'kawa', 'deriUstasi'],
    lighting: NIGHT,
    lines: [
      'Şehri İçkale’deki zalim hükümdar Dehak yönetiyordu. Kötülüğü öyle büyüdü ki omuzlarından iki kara yılan çıktı.',
      'Yılanlar her gün iki gencin beyniyle beslenmek istiyordu. Dev muhafızlar Dêw’ler, her sabah Sur İçi’nden iki genci İçkale’ye sürüklerdi.',
    ],
    enter: (ctx) => {
      stage(ctx);
      const { cast } = ctx;
      cast.youths.forEach((y, i) => {
        y.reset(g(ROAD_X - 0.8 + i * 1.6, GATE.z + 16), Math.PI);
        y.speedMul = 0.8;
        y.followPath([g(ROAD_X - 0.8 + i * 1.6, GATE.z - 4), g(DEHAK_SPOT.x - 3 + i * 1.6, DEHAK_SPOT.z + 12), g(DEHAK_SPOT.x - 0.8 + i * 1.6, DEHAK_SPOT.z + 3.2)], () =>
          y.faceTowards(cast.dehak.position),
        );
      });
      [cast.dews[2], cast.dews[3]].forEach((d, i) => {
        d.reset(g(ROAD_X - 3.5 + i * 7, GATE.z + 21), Math.PI);
        d.speedMul = 1.55;
        d.followPath([g(ROAD_X - 3.5 + i * 7, GATE.z - 4), g(DEHAK_SPOT.x - 5 + i * 10, DEHAK_SPOT.z + 11)], () => d.faceTowards(cast.dehak.position));
      });
    },
    shot: (ctx) =>
      ctx.t < 11
        ? follow(ctx.cast.youths[0], v(7, 3.6, -8), v(0, 1.3, 2))
        : { pos: cam(DEHAK_SPOT.x + 4.5, 3.4, DEHAK_SPOT.z + 6), look: cam(DEHAK_SPOT.x, 2, DEHAK_SPOT.z) },
    isDone: (ctx) => ctx.t > 16,
  },
  {
    title: 'Demirci Kawa ve Deri Ustası',
    cast: ['dehak', 'dew', 'kawa', 'deriUstasi'],
    lighting: { ...NIGHT, fogDensity: 0.0016, keyIntensity: 0.4 },
    lines: [
      'Bakırcılar Çarşısı’ndaki demirhanede Demirci Kawa örse her çekiç indirdiğinde öfkesi biraz daha büyüyordu. Oğullarının çoğunu Dehak’ın yılanlarına kurban vermişti.',
      'Yanındaki Deri Ustası ise direnişin sembolü olacak deri önlüğü hazırlıyordu.',
    ],
    enter: (ctx) => {
      stage(ctx);
      const { cast, world } = ctx;
      world.forgeActive = 1;
      cast.kawa.hammering = true;
      cast.kawa.onStrike = () => {
        world.sparks.emit(world.city.anvilTop, 36);
        ctx.audio.hammer();
      };
      ctx.audio.setFire(0.5);
    },
    update: wander,
    shot: () => ({ pos: v(P.ors.x + 3.4, 2.1, P.ors.z + 5.4), look: v(P.ors.x - 0.2, 1.1, P.ors.z) }),
  },
  {
    title: 'Dağlara Kaçanlar',
    cast: ['dehak', 'dew', 'kawa', 'deriUstasi', 'genc'],
    lighting: { ...NIGHT, keyColor: 0xa8bcff, keyIntensity: 1.3, exposure: 1.4, fogColor: 0x1a2438, fogDensity: 0.0008, hemiSky: 0x5a70a0, hemiIntensity: 0.45 },
    lines: [
      'Saray aşçıları gençlere acıdı. Her gün birini gizlice kurtarıp yılanlara koyun beyni verdiler.',
      'Kurtulan gençler Yeni Kapı’dan çıkıp Hevsel’in karanlığından geçerek dağlara kaçtı. Anlatılara göre Kürtler, o dağlarda büyüyen gençlerin torunlarıdır.',
    ],
    enter: (ctx) => {
      stage(ctx);
      ctx.cast.youths.forEach((y, i) => {
        y.reset(g(ROAD_X - 1 + i * 1.6, GATE.z + 30), 0);
        y.followPath(
          [g(ROAD_X - 1 + i, EWZ(ROAD_X) + i), g(YENI.x - 2, YENI.z + i * 1.2), g(YENI.x + 20, YENI.z + i), g(235, 12), g(268, -10), g(290, -160), g(300, -380)],
          () => (y.root.visible = false),
        );
      });
    },
    shot: (ctx) =>
      ctx.cast.youths[0].position.x > YENI.x + 8
        ? follow(ctx.cast.youths[0], v(-16, 17, 18), v(4, 0, -10))
        : follow(ctx.cast.youths[0], v(-7, 5.5, 9), v(3, 1.2, -6)),
    isDone: (ctx) => ctx.t > 16,
  },
  {
    title: 'Şahmaran',
    cast: ['dehak', 'dew', 'kawa', 'deriUstasi', 'genc', 'sahmaran'],
    note: 'Oyun uyarlaması: Şahmaran ile Kawa’nın karşılaşması özgün anlatılarda yoktur.',
    lighting: { ...NIGHT, keyColor: 0x80ffd0, keyIntensity: 0.35, hemiSky: 0x2a6a5a, fogColor: 0x0c1c1a, fogDensity: 0.0017, lamps: 0.6 },
    lines: [
      'Bir gece Kawa’nın karşısına, Urfa Kapı yakınlarındaki kadim kuyudan yılanların şahı Şahmaran çıktı.',
      '“Dehak’ın yılanları benim soyumdan değil, onun kötülüğünden doğdu,” dedi. “Kötülüğün kökü kesilince onlar da yok olur.”',
    ],
    enter: (ctx) => {
      stage(ctx);
      const { cast } = ctx;
      cast.kawa.reset(g(P.kuyu.x + 12, P.kuyu.z + 7), -Math.PI / 2);
      cast.kawa.moveTo(g(P.kuyu.x + 3.4, P.kuyu.z + 0.6), () => {
        ctx.vars.arrived = 1;
        cast.kawa.faceTowards(P.kuyu);
      });
      cast.sahmaran.root.visible = true;
    },
    update: (ctx, dt) => {
      const s = ctx.cast.sahmaran;
      if (!ctx.vars.arrived) return;
      ctx.vars.rise = Math.min(1, (ctx.vars.rise ?? 0) + dt * 0.4);
      s.root.position.y = THREE.MathUtils.lerp(-4, 0.55, ease(ctx.vars.rise)) + Math.sin(ctx.t * 2) * 0.05;
      s.faceTowards(ctx.cast.kawa.position);
      ctx.world.mystic = ctx.vars.rise;
    },
    shot: (ctx) =>
      ctx.vars.arrived
        ? { pos: v(P.kuyu.x + 7.5, 2.6, P.kuyu.z + 6.5), look: v(P.kuyu.x + 0.8, 1.9, P.kuyu.z) }
        : follow(ctx.cast.kawa, v(4, 3, 7)),
    isDone: (ctx) => (ctx.vars.rise ?? 0) >= 1,
  },
  {
    title: 'Ayaklanma',
    cast: ['dehak', 'dew', 'kawa', 'deriUstasi', 'genc', 'sahmaran', 'halk'],
    lighting: L({
      sunElevation: -1.5,
      sunAzimuth: 95,
      exposure: 1.15,
      keyColor: 0xff9a60,
      keyIntensity: 1.6,
      hemiSky: 0xc08070,
      hemiGround: 0x24120c,
      hemiIntensity: 0.32,
      fogColor: 0x3a1c16,
      fogDensity: 0.0011,
      stars: 0.25,
      lamps: 1,
    }),
    lines: [
      'Kawa, Deri Ustası’nın hazırladığı deri önlüğü bir mızrağa bağlayıp sancak yaptı ve halkı çağırdı.',
      'Amed halkı meşalelerle Yenikapı Caddesi’nde toplandı ve İçkale’nin Artuklu Kemeri önündeki Dêw’lere yürüdü.',
    ],
    enter: (ctx) => {
      stage(ctx);
      const { cast } = ctx;
      const sx = ROAD_X - 22;
      cast.kawa.reset(g(sx, EWZ(sx)), Math.PI / 2);
      cast.kawa.setBanner(true);
      cast.usta.reset(g(sx - 2.5, EWZ(sx) - 1.6), Math.PI / 2);
      cast.people.forEach((p, i) => {
        p.reset(g(sx - 5 - Math.floor(i / 6) * 2.4, EWZ(sx) - 6 + (i % 6) * 2.4), Math.PI / 2);
        if (i % 2 === 0) p.setTorch(true);
      });
      cast.dews.forEach((d, i) => d.reset(g(GATE.x - 6 + i * 4, GATE.z + 12), 0));
      ctx.audio.setFire(0.3);
    },
    update: (ctx) => {
      const { cast } = ctx;
      if (!ctx.vars.marched && ctx.t > 1.5) {
        ctx.vars.marched = 1;
        const route = (off: THREE.Vector3) => [g(ROAD_X + off.x * 0.5, EWZ(ROAD_X) + off.z * 0.3), g(ROAD_X + off.x * 0.8, GATE.z + 34 + off.z)];
        const go = (a: Actor, off: THREE.Vector3) => {
          a.speedMul = 1.35;
          a.followPath(route(off));
        };
        go(cast.kawa, g(0, 0));
        go(cast.usta, g(-2, 1.5));
        cast.people.forEach((p, i) => go(p, g(-6 + (i % 6) * 2.4, 3 + Math.floor(i / 6) * 2)));
      }
      const near = cast.dews.some((d) => d.position.distanceTo(cast.kawa.position) < 24);
      if (!ctx.vars.started && ctx.vars.marched && (near || ctx.t > 30)) {
        ctx.vars.started = 1;
        ctx.battle = new Battle([cast.kawa, cast.usta, ...cast.people, ...cast.dews]);
      }
    },
    shot: (ctx) => {
      if (!ctx.battle) return follow(ctx.cast.kawa, v(-9, 7, 13), v(5, 1, -6));
      const alive = [ctx.cast.kawa, ...ctx.cast.dews].filter((a) => a.alive);
      const c = alive.reduce((s, a) => s.add(a.position), new THREE.Vector3()).divideScalar(alive.length);
      return { pos: c.clone().add(v(-4, 13, 16)), look: c.clone().setY(1) };
    },
    isDone: (ctx) => !!ctx.battle && ctx.battle.isDefeated('zulum'),
  },
  {
    title: 'Dehak’ın Sonu',
    cast: ['dehak', 'dew', 'kawa', 'deriUstasi', 'genc', 'sahmaran', 'halk'],
    lighting: L({
      sunElevation: 1.5,
      sunAzimuth: 95,
      exposure: 0.95,
      keyColor: 0xffa060,
      keyIntensity: 1.8,
      hemiSky: 0xd09070,
      hemiGround: 0x2a1610,
      fogColor: 0x6a3a28,
      fogDensity: 0.0009,
      stars: 0.05,
      lamps: 0.8,
    }),
    lines: [
      'Kawa, Artuklu Kemeri’nden İçkale’ye girdi, Hz. Süleyman Camii’nin minaresinin gölgesinden geçip höyüğün tepesindeki saraya dayandı. Çekicini kaldırdı ve Dehak’ı yere serdi.',
      'Dehak’la birlikte karanlık yılanları da yok oldu.',
    ],
    enter: (ctx) => {
      stage(ctx);
      const { cast, world } = ctx;
      cast.dews.forEach((d) => (d.root.visible = false));
      cast.kawa.reset(g(GATE.x, GATE.z + 14), Math.PI);
      cast.kawa.setBanner(true);
      cast.usta.reset(g(GATE.x - 2.5, GATE.z + 16), Math.PI);
      cast.people.forEach((p, i) => {
        p.reset(g(GATE.x - 6 + (i % 6) * 2.4, GATE.z + 19 + Math.floor(i / 6) * 2.2), Math.PI);
        if (i % 2 === 0) p.setTorch(true);
        p.speedMul = 1.3;
        p.followPath([g(GATE.x - 3 + (i % 6) * 1.2, GATE.z - 6), g(DEHAK_SPOT.x - 9 + (i % 6) * 3.6, DEHAK_SPOT.z + 13 + Math.floor(i / 6) * 1.8)]);
      });
      cast.usta.speedMul = 1.3;
      cast.usta.followPath([g(GATE.x - 1, GATE.z - 6), g(DEHAK_SPOT.x - 3, DEHAK_SPOT.z + 6)]);
      cast.kawa.speedMul = 1.3;
      cast.kawa.followPath([g(GATE.x, GATE.z - 6), g(DEHAK_SPOT.x - 1, DEHAK_SPOT.z + 12), g(DEHAK_SPOT.x, DEHAK_SPOT.z + 2.7)], () => (ctx.vars.arrived = 1));
      cast.dehak.setHpVisible(true);
      cast.kawa.onStrike = () => {
        const d = cast.dehak;
        d.takeDamage(d.maxHp / 3 + 1);
        world.sparks.emit(d.position.clone().setY(1.6), 20);
        ctx.audio.impact();
        ctx.shake(d.alive ? 0.25 : 0.9);
        if (!d.alive) {
          ctx.vars.deadAt = ctx.t;
          world.setBraziers(false);
          cast.people.forEach((p) => (p.raise = 1));
        }
      };
    },
    update: (ctx) => {
      const { kawa, dehak } = ctx.cast;
      if (!ctx.vars.arrived || !dehak.alive) {
        kawa.hammering = false;
        return;
      }
      kawa.faceTowards(dehak.position);
      dehak.faceTowards(kawa.position);
      kawa.hammering = true;
    },
    shot: (ctx) =>
      ctx.vars.arrived
        ? { pos: cam(DEHAK_SPOT.x - 5.4, 3.1, DEHAK_SPOT.z - 2.2), look: cam(DEHAK_SPOT.x + 0.4, 1.5, DEHAK_SPOT.z + 2) }
        : follow(ctx.cast.kawa, v(-6, 4, 9), v(0, 1.6, -5)),
    isDone: (ctx) => !!ctx.vars.deadAt && ctx.t - ctx.vars.deadAt > 2.5,
  },
  {
    title: 'Newroz',
    cast: ['dehak', 'dew', 'kawa', 'deriUstasi', 'genc', 'sahmaran', 'halk'],
    lighting: L({
      sunElevation: 6,
      sunAzimuth: 100,
      turbidity: 7,
      exposure: 0.62,
      keyColor: 0xffc890,
      keyIntensity: 3,
      hemiSky: 0xffd8b8,
      hemiGround: 0x5a3a22,
      hemiIntensity: 0.45,
      fogColor: 0xe0ac80,
      fogDensity: 0.00035,
      lamps: 0.4,
    }),
    lines: [
      'Kawa, Deri Ustası ve bütün Amed halkı Keçi Burcu’nda, burçlarda, On Gözlü Köprü’de ve dağların doruklarında ateşler yaktı.',
      'Ateşler dağdan dağa yayıldı, haber bütün Mezopotamya’ya ulaştı. O gün yeni bir gün oldu: Newroz.',
    ],
    enter: (ctx) => {
      stage(ctx);
      const { cast, world } = ctx;
      world.setBraziers(false);
      cast.dehak.root.visible = false;
      cast.dews.forEach((d) => (d.root.visible = false));
      cast.kawa.reset(g(P.dortYol.x + 2.5, P.dortYol.z - 5.4), 0.3);
      cast.kawa.setBanner(true);
      cast.kawa.raise = 1;
      cast.usta.reset(g(P.dortYol.x - 2.5, P.dortYol.z - 5.2), -0.3);
      cast.usta.cheer = 0.6;
      cast.youths.forEach((y, i) => {
        y.reset(g(P.dortYol.x - 4 + i * 8, P.dortYol.z + 5.4), Math.PI);
        y.cheer = 1;
      });
      cast.people.forEach((p, i) => {
        const a = (i / cast.people.length) * Math.PI * 2;
        p.reset(g(P.dortYol.x + Math.cos(a) * 9, P.dortYol.z + Math.sin(a) * 9), 0);
        p.speedMul = 0.33;
        if (i % 3 === 0) p.setTorch(true);
      });
      ctx.vars.lit = 0;
      ctx.vars.timer = 0;
      ctx.audio.setFire(1);
    },
    update: (ctx, dt) => {
      const { cast, world } = ctx;
      // Halay: halk ateşin çevresinde döner
      cast.people.forEach((p, i) => {
        const a = (i / cast.people.length) * Math.PI * 2 + ctx.t * 0.13 + 0.35;
        p.moveTo(g(P.dortYol.x + Math.cos(a) * 9, P.dortYol.z + Math.sin(a) * 9));
        p.cheer = 0.35;
      });
      ctx.vars.timer += dt;
      if (ctx.vars.lit < world.newrozFires.length && ctx.vars.timer > 0.3) {
        ctx.vars.timer = 0;
        world.newrozFires[ctx.vars.lit++].setLit(true);
      }
    },
    shot: (ctx) => {
      const k = ease(Math.min(1, ctx.t / 30));
      return {
        pos: v(1.5, 4.5, P.dortYol.z + 24).lerp(v(430, 230, 470), k),
        look: v(0, 2, P.dortYol.z).lerp(v(60, -6, -40), k),
      };
    },
    isDone: (ctx) => ctx.vars.lit >= ctx.world.newrozFires.length,
  },
];

/** Gezme modu için ortak sahne. */
export function stageExplore(ctx: StoryContext): void {
  stage(ctx);
  ctx.world.sky.set(LIGHT_DAY);
}
export { wander };
