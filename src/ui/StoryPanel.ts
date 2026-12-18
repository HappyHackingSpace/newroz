import { CHARACTERS, ROLE_COLORS, ROLE_LABELS, type CharacterId } from '../story/characters';
import type { StoryView } from '../story/StoryDirector';

const $ = (id: string) => document.getElementById(id)!;

/** Alt yazı paneli + bölüm noktaları + karakter kartları. */
export class StoryPanel implements StoryView {
  private readonly dots: HTMLButtonElement[] = [];
  private lastCast = '';
  onGoTo: (i: number) => void = () => {};

  constructor(total: number) {
    const dots = $('chapter-dots');
    for (let i = 0; i < total; i++) {
      const b = document.createElement('button');
      b.type = 'button';
      b.title = `Bölüm ${i + 1}`;
      b.addEventListener('click', () => this.onGoTo(i));
      dots.appendChild(b);
      this.dots.push(b);
    }
    let collapsed = false;
    $('char-toggle').addEventListener('click', () => {
      collapsed = !collapsed;
      $('char-list').classList.toggle('collapsed', collapsed);
      $('char-toggle').textContent = collapsed ? 'Karakterler ▸' : 'Karakterler ▾';
    });
  }

  setChapter(index: number, total: number, title: string): void {
    $('chapter-badge').textContent = `Bölüm ${index + 1}/${total} · ${title}`;
    this.dots.forEach((d, i) => {
      d.classList.toggle('active', i === index);
      d.classList.toggle('done', i < index);
    });
    ($('btn-prev') as HTMLButtonElement).disabled = index === 0;
    $('btn-next').textContent = index === total - 1 ? 'Başa Dön ↺' : 'İleri →';
  }

  setText(text: string): void {
    const el = $('story-text');
    if (el.textContent !== text) el.textContent = text;
  }

  setNote(note?: string): void {
    $('story-note').textContent = note ?? '';
  }

  setHint(hint: string): void {
    const el = $('story-hint');
    if (el.textContent !== hint) el.textContent = hint;
  }

  setAuto(on: boolean): void {
    const b = $('btn-auto');
    b.classList.toggle('active', on);
    b.textContent = on ? '⏸ Otomatik' : '▶ Otomatik';
  }

  setCast(ids: CharacterId[]): void {
    const key = ids.join(',');
    if (key === this.lastCast) return;
    this.lastCast = key;
    const list = $('char-list');
    list.innerHTML = '';
    for (const id of ids) {
      const c = CHARACTERS[id];
      const card = document.createElement('div');
      card.className = 'card';
      card.style.borderLeftColor = ROLE_COLORS[c.role];
      card.innerHTML = `
        <div class="head"><span class="name">${c.name}</span><span class="role" style="color:${ROLE_COLORS[c.role]}">${ROLE_LABELS[c.role]}</span></div>
        <div class="ku">${c.kurmanci} · ${c.title}</div>
        <div class="desc">${c.description}</div>
        ${c.uyarlama ? '<div class="uy">Oyun için eklenmiş karakter</div>' : ''}`;
      list.appendChild(card);
    }
  }
}
