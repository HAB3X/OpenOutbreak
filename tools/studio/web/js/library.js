// The Library: every object of every room's model in the scenario, as a scrolling grid of pictures. Pick one, then click in the room to put copies down.
import { store, setTool, on, emit } from "./scene.js";
import { el } from "./ui.js";
import { api } from "./api.js";
import { modelKey } from "./gl.js";
import { re4Source } from "./scenery.js";

const SHELL = 3500;      // wider than this is a room's own floor and walls
const KINDS = [["all", "All"], ["enemies", "Enemies"], ["re4", "Resident Evil 4"], ["weapons", "RE4 items"], ["recent", "Recent"], ["furniture", "Furniture"], ["boxes", "Boxes"], ["bottles", "Bottles"], ["containers", "Containers"], ["decor", "Decor"], ["other", "Other"]];
// what a name says the object is, for the filter chips
const KIND_WORDS = [["furniture", /chair|armchair|bench|table|stool|shelf|cabinet|post|rail|staircase|sink|basin|urinal|tap|beer/i], ["boxes", /box|crate|carton|stack|cube|slab|poster/i], ["bottles", /bottle|decanter|vase|jar|glass/i], ["containers", /barrel|bin|bucket|basket|drum|tank|sack|tube|roller/i], ["decor", /statue|figure|picture|lamp|magazine|coat|cloth|helmet|paper|mop|rod|pipe|hook|handle|baluster|corrugated|panel|plank|sheet/i]];
const kindOf = (name) => (KIND_WORDS.find(([, re]) => re.test(name)) || ["other"])[0];
let panel = null, grid = null, count = null, viewport = null, names = null, note = null;
let state = { kind: "all", where: "all", text: "", unnamed: false, level: "" };     // level: "" for this scenario, else "game:scenario" (another level's objects)
let levels = null;      // every scenario of both games (/api/levels), asked for once
let catalogue = [], built = "";
let enemyModels = null;      // every enemy model on the disc ([{id, cls, file}], /api/characters), asked for once
const ENEMY_NAMES = { 1: "Zombie" };     // the kinds named so far; the rest go by number and picture
let weapons = null;      // the RE4 weapons an item of this scenario can be ({key: "game:scenario", weapons: [{item, name, kind, quantity}]} or {key, error}, /api/re4/weapons)
let re4Bodies = null;      // Resident Evil 4's enemies' bodies ({bodies: [{key, name}]} or {error}, /api/re4/enemies), asked for once
let re4 = null;      // Resident Evil 4's room objects ({objects: [{name, label, size, triangles, lift?}]} or {error}, /api/re4/objects), asked for once

// the enemies the Library offers: every model on the disc, placeable when some scenario of this game has that kind (the game has AI only for those:
// bh_enemies.kinds_of); the patch builder makes one from that kind's own record (bh_enemies._of_kind_here; measured in File 1, a giant wasp of another
// scenario put in the first scenario's toilets flew at the party). Kinds that lie in wait in their own scenarios (the dogs) wait here too
function enemyCards() {
  return (enemyModels || []).map((e) => ({ enemy: e, name: `${ENEMY_NAMES[e.id] || "Enemy kind " + e.id} · class ${e.cls}`, placeable: e.placeable }))
    .sort((a, b) => (b.placeable - a.placeable) || a.enemy.id - b.enemy.id || a.enemy.cls - b.enemy.cls);
}

// the last objects picked, newest first (kept in this browser only: a convenience, the page works without it)
const RECENT = "studio-library-recent";
function recent() { try { return JSON.parse(localStorage.getItem(RECENT) || "[]"); } catch (e) { return []; } }
function remember(it) { try { localStorage.setItem(RECENT, JSON.stringify([signature(it), ...recent().filter((k) => k !== signature(it))].slice(0, 12))); } catch (e) { /* no storage: nothing remembered */ } }

// the name of a shape of this game, or null (the names are loaded once the Library or the page's boot has asked)
export const nameOf = (key) => (names && names[`${store.game}:${key}`]) || null;
export const loadShapeNames = () => loadNames();

// the names given to shapes by looking at them (web/library_names.json, keyed by game and shape); a shape without one shows by its look and size
async function loadNames() {
  if (names) return;
  const res = await fetch("/library_names.json");
  if (!res.ok) throw new Error("library_names.json: " + res.statusText);
  names = await res.json();
}

// the size class of an object from its box (tall: taller than it is wide and big enough to matter)
function sizeOf(lo, hi) {
  const w = Math.max(hi[0] - lo[0], hi[2] - lo[2]), h = hi[1] - lo[1], big = Math.max(w, h);
  if (h > 150 && h > w * 1.4) return "tall";
  if (big < 60) return "small";
  if (big < 250) return "medium";
  return "large";
}

// the objects of every loaded model; ones alike in shape and size (the same chair in two rooms) show once, counted
// `sources` [{room, game, scenario}] the room models to take them from (this scenario's by default, with no game named)
function build(renderer, sources = [store.room, ...store.scene.rooms.map((r) => r.file).filter((f) => f !== store.room)].map((room) => ({ room }))) {
  const seen = new Map(), out = [];
  for (const source of sources) {
    const file = modelKey(source), game = source.game || store.game;
    const m = renderer.models[file];
    if (!m) continue;
    for (const mesh of m.meshes) {
      const lo = mesh.lo, hi = mesh.hi;
      if (mesh.hide || hi[0] - lo[0] > SHELL || hi[2] - lo[2] > SHELL) continue;
      const tris = mesh.groups.reduce((n, g) => n + g.count / 3, 0);
      if (tris < 4) continue;
      const d = [0, 1, 2].map((k) => hi[k] - lo[k]), most = Math.max(...d), least = Math.min(...d);
      // a prop stands on its own: not a light's glow or a shadow (see-through), a flat decal, a sliver or a piece of wall
      const raw = m.raw.meshes.find((x) => x.mesh === mesh.mesh);
      const prop = raw && !mesh.blend && !mesh.additive && most <= 500 && most >= 12 && least >= 6 && tris >= 12 && most / least <= 10 && inOnePiece(raw);
      const key = [tris, ...[0, 1, 2].map((k) => Math.round(hi[k] - lo[k]))].join(",");
      const hit = seen.get(key);
      if (hit) { hit.rooms.add(file); continue; }
      const it = { key: file, room: source.room, game: source.game, scenario: source.scenario, mesh: mesh.mesh, prop, size: sizeOf(lo, hi), dims: [0, 1, 2].map((k) => Math.round(hi[k] - lo[k])), tris, rooms: new Set([source.room]) };
      it.name = names[`${game}:${key}`] || null;
      it.kind = kindOf(it.name || "");
      seen.set(key, it); out.push(it);
    }
  }
  return out;
}

const b64 = (s, T) => { const bin = atob(s), u = new Uint8Array(bin.length); for (let i = 0; i < bin.length; i++) u[i] = bin.charCodeAt(i); return new T(u.buffer); };

// one solid thing, not scattered pieces (a room's decals, trims and glints are one object of many separate bits): most of its triangles are joined into one piece
function inOnePiece(raw) {
  const pos = b64(raw.p, Float32Array), id = new Map(), parent = [];
  const find = (a) => { while (parent[a] !== a) { parent[a] = parent[parent[a]]; a = parent[a]; } return a; };
  const vertex = [];
  for (let i = 0; i < pos.length; i += 3) {
    const key = `${Math.round(pos[i])},${Math.round(pos[i + 1])},${Math.round(pos[i + 2])}`;
    if (!id.has(key)) { id.set(key, parent.length); parent.push(parent.length); }
    vertex.push(id.get(key));
  }
  const tris = [];
  for (const g of raw.groups) { const idx = b64(g.i, Uint32Array); for (let t = 0; t + 2 < idx.length; t += 3) { tris.push([vertex[idx[t]], vertex[idx[t + 1]], vertex[idx[t + 2]]]); parent[find(vertex[idx[t]])] = find(vertex[idx[t + 1]]); parent[find(vertex[idx[t + 1]])] = find(vertex[idx[t + 2]]); } }
  const count = new Map();
  for (const t of tris) count.set(find(t[0]), (count.get(find(t[0])) || 0) + 1);
  return Math.max(0, ...count.values()) >= tris.length * 0.7;
}

// every object of the scenario once (for the page's console and for naming them)
export async function allObjects(vp) { await loadNames(); viewport = vp; if (stamp(vp.renderer) !== built) { catalogue = build(vp.renderer); built = stamp(vp.renderer); } return catalogue; }
export const signature = (it) => [it.tris, ...it.dims].join(",");

const stamp = (renderer) => state.level + "|" + store.room + "|" + Object.keys(renderer.models).length;

// pictures are drawn one at a time as the cards come into view, and again if the game's pictures were still arriving
const watcher = new IntersectionObserver((entries) => entries.forEach((e) => { if (e.isIntersecting) { watcher.unobserve(e.target); paint(e.target, 0); } }), { root: null, rootMargin: "200px" });
function paint(card, tries) {
  const it = card._item;
  if (it.enemy && !viewport.characterFor(it.enemy)) { if (tries < 20) setTimeout(() => paint(card, tries + 1), 300); return; }     // its model is still on its way
  if (it.re4 && !viewport.renderer.models[it.key]) { viewport.loadRe4Model(it.re4).then(() => paint(card, tries)).catch((e) => console.error(`the RE4 object ${it.re4} couldn't be read`, e)); return; }
  const r = it.enemy ? viewport.renderer.thumbnail(it.enemy.file, null, 128) : viewport.renderer.thumbnail(it.key, it.mesh, 128);
  if (!r) return;
  card.querySelector("img").src = r.url;
  viewport.redraw();
  if (!r.ready && tries < 8) setTimeout(() => paint(card, tries + 1), 500);
}

const label = (it) => it.name || `Unnamed ${it.size === "tall" ? "tall" : it.size} shape`;

function shown() {
  const t = state.text.trim().toLowerCase();
  return catalogue.filter((it) => (it.name || (state.unnamed && it.prop)) && (state.kind !== "recent" || recent().includes(signature(it))) && (state.kind === "all" || state.kind === "recent" || it.kind === state.kind) && (state.level || state.where === "all" || it.rooms.has(store.room)) && (!t || (it.name || "").toLowerCase().includes(t)));
}

function fill() {
  grid.innerHTML = "";
  if (state.kind === "enemies") return fillEnemies();
  if (state.kind === "re4") return fillRe4();
  if (state.kind === "weapons") return fillWeapons();
  const list = shown();
  count.textContent = `${list.length} object${list.length === 1 ? "" : "s"}`;
  if (!list.length) grid.append(el("div", { class: "libempty" }, state.where === "here" ? "Nothing like that in this room. Try “Whole scenario”." : "Nothing matches."));
  for (const it of list) {
    const card = el("button", { class: "libcard", title: `${label(it)}\n${it.dims.join(" × ")} · ${it.tris} triangles${it.rooms.size > 1 ? ` · in ${it.rooms.size} rooms` : ""}` });
    card._item = it;
    card.append(el("img", { alt: "" }), el("span", {}, label(it)));
    if (store.libraryPick && modelKey(store.libraryPick) === it.key && store.libraryPick.mesh === it.mesh) card.classList.add("on");
    card.addEventListener("click", () => {
      remember(it);
      store.libraryPick = { room: it.room, mesh: it.mesh, name: label(it), ...(it.game ? { game: it.game, scenario: it.scenario } : {}) };
      setTool("library");
      panel.classList.remove("on");       // out of the way so the room can be clicked; the Library button brings it back
      document.getElementById("libbtn")?.classList.add("on");
    });
    grid.append(card);
    watcher.observe(card);
  }
}

function fillEnemies() {
  const t = state.text.trim().toLowerCase(), list = enemyCards().filter((it) => !t || it.name.toLowerCase().includes(t));
  count.textContent = `${list.length} enem${list.length === 1 ? "y" : "ies"}`;
  if (!enemyModels) grid.append(el("div", { class: "libempty" }, "Loading the enemies…"));
  for (const it of list) {
    const card = el("button", { class: "libcard" + (it.placeable ? "" : " off"), title: it.placeable ? `${it.name}\n${it.enemy.file}` : `${it.name}\nThis game has no AI for this kind (none of its scenarios has one): its model is on the disc, but it couldn't move or fight here` });
    card._item = it;
    card.append(el("img", { alt: "" }), el("span", {}, it.placeable ? it.name : it.name + " (no AI in this game)"));
    const pick = store.enemyPick;
    if (pick && !pick.body && pick.id === it.enemy.id && pick.cls === it.enemy.cls) card.classList.add("on");
    card.addEventListener("click", () => {
      if (!it.placeable) { emit("note", "This game has no AI for that kind of enemy"); return; }
      store.enemyPick = { id: it.enemy.id, cls: it.enemy.cls, name: it.name };
      setTool("enemy");
      panel.classList.remove("on");
      document.getElementById("libbtn")?.classList.add("on");
    });
    grid.append(card);
    watcher.observe(card);
  }
  fillRe4Enemies(t);
}

// Resident Evil 4's enemies after Outbreak's: a zombie with an RE4 body and RE4's Ganado for a brain (the inspector changes either); the build
// makes the body from your RE4 disc (tools/bh_enemy_brains.py)
function fillRe4Enemies(t) {
  if (!re4Bodies) { grid.append(el("div", { class: "libempty" }, "Loading Resident Evil 4's enemies…")); return; }
  if (re4Bodies.error) { grid.append(el("div", { class: "libempty" }, "Resident Evil 4's enemies: " + re4Bodies.error)); return; }
  const list = re4Bodies.bodies.filter((b) => !t || b.name.toLowerCase().includes(t) || "resident evil 4 ganado".includes(t));
  count.textContent += ` · ${list.length} from RE4`;
  for (const b of list) {
    const card = el("button", { class: "libcard", title: `${b.name}\nA zombie with this RE4 body and RE4's Ganado for a brain (change either in the inspector)` });
    card.append(el("img", { alt: "", loading: "lazy", src: "/api/re4/enemy/picture?key=" + encodeURIComponent(b.key) }), el("span", {}, b.name));
    const pick = store.enemyPick;
    if (pick && pick.body === b.key) card.classList.add("on");
    card.addEventListener("click", () => {
      store.enemyPick = { id: 1, body: b.key, brain: "ganado", name: b.name };
      setTool("enemy");
      panel.classList.remove("on");
      document.getElementById("libbtn")?.classList.add("on");
    });
    grid.append(card);
  }
}

// Resident Evil 4's room objects: pick one and click in the room, as with the scenario's own; the build makes it from the RE4 disc
function fillRe4() {
  if (!re4) { count.textContent = ""; grid.append(el("div", { class: "libempty" }, "Loading Resident Evil 4's objects…")); return; }
  if (re4.error) { count.textContent = ""; grid.append(el("div", { class: "libempty" }, re4.error)); return; }
  const t = state.text.trim().toLowerCase(), list = re4.objects.filter((o) => !t || o.label.toLowerCase().includes(t) || o.name.includes(t));
  count.textContent = `${list.length} object${list.length === 1 ? "" : "s"}`;
  for (const o of list) {
    const src = re4Source(o.name);
    const card = el("button", { class: "libcard", title: `${o.label} (RE4 ${o.name})\n${o.size.join(" × ")} · ${o.triangles} triangles` });
    card._item = { re4: o.name, key: src.room, mesh: src.mesh };
    card.append(el("img", { alt: "" }), el("span", {}, o.label));
    if (store.libraryPick && store.libraryPick.room === src.room) card.classList.add("on");
    card.addEventListener("click", () => {
      store.libraryPick = { ...src, name: o.label, ...(o.lift ? { lift: o.lift } : {}) };    // (a window stands over the floor: its lift)
      setTool("library");
      panel.classList.remove("on");
      document.getElementById("libbtn")?.classList.add("on");
    });
    grid.append(card);
    watcher.observe(card);
  }
}

// Resident Evil 4's weapons and their ammunition (tools/guest/re4_weapons_outbreak.py) this scenario can have: pick one and click in the room
// to put a loaded weapon or a full box down; the build makes them (their models, magazines, damage and RE4's rules) with them
function fillWeapons() {
  const here = `${store.game}:${store.scenario}`;
  if (!weapons || weapons.key !== here) { count.textContent = ""; grid.append(el("div", { class: "libempty" }, "Loading Resident Evil 4's weapons…")); return; }
  if (weapons.error) { count.textContent = ""; grid.append(el("div", { class: "libempty" }, weapons.error)); return; }
  const t = state.text.trim().toLowerCase(), list = weapons.weapons.filter((w) => !t || w.name.toLowerCase().includes(t));
  const boxes = list.filter((w) => w.ammo).length, healing = list.filter((w) => w.recovery).length, guns = list.length - boxes - healing;
  count.textContent = `${guns} weapon${guns === 1 ? "" : "s"} · ${boxes} ammunition · ${healing} healing`;
  if (!weapons.weapons.length) grid.append(el("div", { class: "libempty" }, "None of RE4's weapons is made for this scenario: each is made from an Outbreak weapon the scenario has."));
  for (const w of list) {
    const card = el("button", { class: "libcard", title: `${w.name} (RE4 item ${w.item})\nitem kind 0x${w.kind.toString(16).toUpperCase()} · ${w.recovery ? "healing" : `${w.quantity} rounds${w.ammo ? " a box" : " loaded"}`}` });
    // (a mix or the yellow herb: RE4 has no model of it, its item keeps the Outbreak herb's)
    card.append(w.picture === false ? el("div", { class: "libnopic" }, "no RE4 model") : el("img", { alt: "", src: "/api/re4/weapon/picture?item=" + encodeURIComponent(w.item) }), el("span", {}, w.name));
    if (store.weaponPick && store.weaponPick.item === w.item) card.classList.add("on");
    card.addEventListener("click", () => {
      store.weaponPick = { item: w.item, name: w.name, kind: w.kind, quantity: w.quantity };
      setTool("weapon");
      panel.classList.remove("on");
      document.getElementById("libbtn")?.classList.add("on");
    });
    grid.append(card);
  }
}

async function open() {
  const here = `${store.game}:${store.scenario}`;
  if (!weapons || weapons.key !== here) api.re4Weapons().then((r) => { weapons = { key: here, ...r }; if (panel && state.kind === "weapons") fill(); }).catch((e) => { weapons = { key: here, error: "Resident Evil 4's weapons couldn't be listed: " + e.message }; if (panel && state.kind === "weapons") fill(); });
  if (!re4) api.re4Objects().then((r) => { re4 = r; if (panel && state.kind === "re4") fill(); }).catch((e) => { re4 = { error: "Resident Evil 4's objects couldn't be listed: " + e.message }; if (panel && state.kind === "re4") fill(); });
  if (!re4Bodies) api.re4Enemies().then((r) => { re4Bodies = r; if (panel && state.kind === "enemies") fill(); }).catch((e) => { re4Bodies = { error: e.message }; if (panel && state.kind === "enemies") fill(); });
  if (!enemyModels) api.characters().then((list) => { enemyModels = list; if (panel && state.kind === "enemies") fill(); }).catch((e) => console.error("the enemy models couldn't be listed", e));
  await loadNames();
  if (!panel) {
    const chips = el("div", { class: "libchips" });
    const mk = (label, active, f) => { const b = el("button", { class: "chip" + (active ? " on" : "") }, label); b.addEventListener("click", () => { f(); [...b.parentElement.children].forEach((c) => c.classList.toggle("on", c === b)); fill(); }); return b; };
    chips.append(...KINDS.map(([id, label]) => mk(label, id === state.kind, () => (state.kind = id))));
    const where = el("div", { class: "libchips" });
    where.append(mk("Whole scenario", state.where === "all", () => (state.where = "all")), mk("This room", state.where === "here", () => (state.where = "here")));
    const rare = el("button", { class: "chip", title: "Also list shapes nobody has named yet (rough pieces of rooms)" }, "Unnamed shapes");
    rare.addEventListener("click", () => { state.unnamed = !state.unnamed; rare.classList.toggle("on", state.unnamed); fill(); });
    where.append(rare);
    const level = el("select", { class: "libsearch", title: "Whose objects: this scenario's, or any level's of either game (their pictures come along when you put one down)" });
    level.append(el("option", { value: "" }, "This scenario's objects"));
    api.levels().then((list) => {
      levels = list;
      for (const l of list) if (!(l.game === store.game && l.scenario === store.scenario)) level.append(el("option", { value: `${l.game}:${l.scenario}` }, `${l.game === "file1" ? "File 1" : "File 2"} · scenario ${l.scenario} (${l.rooms.length} rooms)`));
    }).catch((e) => console.error("the levels couldn't be listed", e));
    level.addEventListener("change", () => useLevel(level.value));
    const search = el("input", { class: "libsearch", placeholder: "Search…  (bottle, box, chair)" });
    search.addEventListener("input", () => { state.text = search.value; fill(); });
    const head = el("div", { class: "libhead" }, el("b", {}, "Library"), count = el("span", { class: "libcount" }), (() => { const x = el("button", { class: "libclose", title: "Close  (B)" }, "×"); x.addEventListener("click", close); return x; })());
    grid = el("div", { class: "libgrid" });
    note = el("div", { class: "libnote" });
    panel = el("div", { class: "float", id: "library" }, head, level, search, where, chips, note, grid);
    document.getElementById("view").append(panel);
  }
  const key = stamp(viewport.renderer);
  if (key !== built) { catalogue = build(viewport.renderer, ...(state.level ? [levelSources()] : [])); built = key; }
  // a game whose shapes nobody has named yet: they all show, each by its picture
  const unnamedGame = !catalogue.some((it) => it.name);
  if (unnamedGame) state.unnamed = true;
  note.textContent = unnamedGame ? "These shapes aren't named yet: go by the pictures." : "";
  panel.classList.add("on");
  document.getElementById("libbtn")?.classList.add("on");
  fill();
}

// the rooms of the level picked (another scenario's, of either game) as Library sources
function levelSources() {
  const [game, scenario] = state.level.split(":"), l = (levels || []).find((x) => x.game === game && x.scenario === +scenario);
  return l ? l.rooms.map((room) => ({ room, game, scenario: +scenario })) : [];
}

// another level's objects: its rooms' models are fetched (once each; the room you are in keeps its own), then listed as this scenario's are
async function useLevel(value) {
  state.level = value;
  if (value) {
    const sources = levelSources();
    for (let k = 0; k < sources.length; k++) {
      note.textContent = `Loading the level's rooms… ${k + 1} of ${sources.length}`;
      await viewport.loadLevelModel(sources[k]);
    }
    note.textContent = "Objects of another level: their pictures are brought into this scenario when you put one down.";
  } else note.textContent = "";
  catalogue = build(viewport.renderer, ...(value ? [levelSources()] : [])); built = stamp(viewport.renderer);
  if (!catalogue.some((it) => it.name)) state.unnamed = true;      // a level nobody has named shapes in yet: they all show, each by its picture
  fill();
}

export function close() {
  if (panel) panel.classList.remove("on");
  document.getElementById("libbtn")?.classList.remove("on");
  if (store.tool === "library") setTool("select");
}

export function toggle(vp) {
  viewport = vp;
  if (panel && panel.classList.contains("on")) close(); else open();
}

on("room", () => { if (panel && panel.classList.contains("on")) open(); });
