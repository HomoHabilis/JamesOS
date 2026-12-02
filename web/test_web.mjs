// SPDX-License-Identifier: GPL-3.0-only
// After SLOOP's web/test_web.mjs, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
//
// Node checks of the installer's JS (no browser, no hardware). Run from the repo root:
//   node web/test_web.mjs
// - fm1pkg.js: productOf and logicalImage on upstream's 3124 from-V15 package (FM1_STOCK_3124, default
//   build/mboot/JamesOS-1.0b-build-3124-from-v15.fwsc as web/base_package.py --mboot writes it; skipped when
//   absent), and loadStockPackage with the official V15 (FM1_STOCK_V15, default build/base/FM-1_015.fwsc as
//   web/base_package.py --v15 writes it; skipped when absent)
// - fm1ota.js: installs, resumes and unplugs against a simulated FM-1
// - installer.js: which package each firmware and each update loader gets, over the routes
//   SLOOP -> official V15 -> this build with m-bootloader -> this build, and JamesOS 1.0 -> MIDI mode -> V15

import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { logicalImage, productOf, validateStockPackage, loadStockPackage, STOCK_V15_SIZE, STOCK_V15_URL } from "./fm1pkg.js";
import { Updater, pack7, unpack7, FM1_PORT, OUR_LOADER } from "./fm1ota.js";
import { firmwareKind, packageFor, packageForLoader, stockRoute, MIDI_MODE, totalReads } from "./installer.js";

let failed = 0;
const ok = (cond, what) => { console.log(`${what.padEnd(72)} ${cond ? "ok" : "FAIL"}`); if (!cond) failed++; };
const eq = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const HERE = fileURLToPath(new URL(".", import.meta.url));

/* ------------------------------------------------------------- packages (fm1pkg.js) --- */
{
  const stock3124 = process.env.FM1_STOCK_3124 || join(HERE, "../build/mboot/JamesOS-1.0b-build-3124-from-v15.fwsc");
  if (existsSync(stock3124)) {
    const raw = new Uint8Array(readFileSync(stock3124));
    const image = logicalImage(raw);
    ok(productOf(raw) === "FM-1_9673124" && image.length === raw.length - 20 && image[47] === raw[48],
      "fm1pkg.js: identity and logical image of the 3124 from-V15 package");
  } else console.log("fm1pkg.js: no 3124 package (run web/base_package.py --mboot build/mboot): skipped");
}

/* the official V15: the page's own copy, else M-VAVE's */
{
  const file = process.env.FM1_STOCK_V15 || join(HERE, "../build/base/FM-1_015.fwsc");
  const tried = [];
  const host = (files) => async (url) => { tried.push(url); return files[url] ? new Response(files[url]) : new Response(null, { status: 404 }); };
  const urls = ["firmware/FM-1_015.fwsc", STOCK_V15_URL];

  const e1 = await loadStockPackage(urls, host({})).then(() => null, (x) => x);
  ok(e1 && /HTTP 404/.test(e1.message) && tried.length === 2, "fm1pkg.js: no V15 anywhere is reported after every source");
  const e2 = await loadStockPackage(urls, host({ [urls[0]]: new Uint8Array(STOCK_V15_SIZE) })).then(() => null, (x) => x);
  ok(e2 && /HTTP 404/.test(e2.message), "fm1pkg.js: a wrong V15 copy is never used");
  if (existsSync(file)) {
    const v15 = new Uint8Array(readFileSync(file));
    tried.length = 0;
    const a = await loadStockPackage(urls, host({ [urls[0]]: v15, [urls[1]]: v15 }));
    ok(a.product === "FM-1_015" && tried.length === 1, "fm1pkg.js: the bundled V15 is used first");
    const b = await loadStockPackage(urls, host({ [urls[0]]: v15.subarray(1), [urls[1]]: v15 }));
    ok(eq(b.image, a.image), "fm1pkg.js: a damaged bundled V15 falls back to M-VAVE's copy");
  } else console.log("fm1pkg.js: no official V15 file (run web/base_package.py --v15): skipped");
}

/* ------------------------------------------------- update protocol (fm1ota.js) --- */
const HS = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7];
const UPGRADE = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];

/* an FM-1 on WebMIDI: identity, then "device asks, host answers" reads of the image */
class FakeFM1 {
  constructor(image, { unplugAfter = Infinity, finalIdentity = "FM-1_9263600", name = "FM-1", identity = "FM-1_9263600", loader = "ota-FM-1_904" } = {}) {
    this.image = image; this.unplugAfter = unplugAfter; this.served = 0; this.bad = 0;
    this.finalIdentity = finalIdentity; this.loader = loader;
    this.access = { inputs: new Map(), outputs: new Map() };
    this.boot(identity, name);
  }
  boot(identity, name) {
    this.identity = identity; this.waiting = null; this.queue = [];
    for (const m of [this.access.inputs, this.access.outputs]) { for (const p of m.values()) p.state = "disconnected"; m.clear(); }
    const id = Math.random().toString(36).slice(2);
    this.input = { id: "i" + id, name, state: "connected", onmidimessage: null, open: async () => {} };
    this.output = { id: "o" + id, name, state: "connected", open: async () => {}, send: (d) => {
      if (this.output.state !== "connected") throw new Error("InvalidStateError");
      setTimeout(() => this.rx(Array.from(d)), 1);
    } };
    this.access.inputs.set(this.input.id, this.input);
    this.access.outputs.set(this.output.id, this.output);
  }
  tx(bytes) { const i = this.input; setTimeout(() => { if (i.state === "connected" && i.onmidimessage) i.onmidimessage({ data: Uint8Array.from(bytes) }); }, 1); }
  rx(d) {
    if (eq(d, HS)) {
      const t = [...new TextEncoder().encode(this.identity)];
      const body = [0, 0x59, 0x11, 0, 0, 0, ...t, ...new Array(28 - t.length).fill(0)];
      this.tx([0xF0, ...pack7(body), 0xF7]);
    } else if (eq(d, UPGRADE)) {
      this.queue = this.identity.startsWith("ota-")
        ? [...Array.from({ length: 6 }, (_, k) => [k * 512, 512]), [0xF0000000, 8]]
        : [[0, 64], [0x40, 160], [0x1000, 512], [0xE0000000, 8]];
      this.next();
    } else if (this.waiting) {
      const u = unpack7(d.slice(1, -1));
      const [addr, len] = this.waiting;
      const got = u.slice(14, 14 + (addr >= 0xE0000000 ? 8 : len));
      const want = addr >= 0xE0000000 ? [...new TextEncoder().encode("success"), 0] : Array.from(this.image.subarray(addr, addr + len));
      if (!eq(got, want)) this.bad++;
      this.waiting = null;
      this.served++;
      if (this.served >= this.unplugAfter) { this.input.state = this.output.state = "disconnected"; return; }
      if (addr === 0xE0000000) setTimeout(() => this.boot(this.loader, "FM-1"), 300);
      else if (addr === 0xF0000000) setTimeout(() => this.boot(this.finalIdentity, "FM-1"), 300);
      else this.next();
    }
  }
  next() {
    const r = this.queue.shift();
    if (!r) return;
    this.waiting = r;
    const [addr, len] = r;
    const u = [0, 0x59, 0x30, 0, 0, 0, 0, addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, (addr >>> 24) & 0xFF, len & 0xFF, len >> 8, 0];
    let s = 0;
    for (let i = 6; i < 14; i++) s += u[i];
    u.push(~s & 0xFF);
    this.tx([0xF0, ...pack7(u), 0xF7]);
  }
}


const image = Uint8Array.from({ length: 0x2000 }, (_, i) => (i * 7) & 0xFF);
const APP = "FM-1_9263600", APP_LOADER = "ota-FM-1_904";

{
  const dev = new FakeFM1(image);
  const steps = [];
  const got = await new Updater(dev.access).install(image, APP, (k) => steps.push(k));
  ok(got === APP && dev.bad === 0 && steps.includes("write") && steps.at(-1) === "done",
    `fm1ota.js: update: JamesOS -> its loader -> this build (${dev.served} reads)`);

  const failedBoot = new FakeFM1(image, { finalIdentity: "FM-1_000" });
  const e0 = await new Updater(failedBoot.access).install(image, APP).then(() => null, (e) => e);
  ok(e0?.code === "mismatch", "fm1ota.js: another identity after the write is not reported as installed");

  const dev2 = new FakeFM1(image, { unplugAfter: 3 });
  dev2.boot(APP_LOADER, "FM-1");
  const t0 = Date.now();
  const done = await new Updater(dev2.access).resume(image);
  ok(done === false && Date.now() - t0 < 6000, "fm1ota.js: unplugged during the write -> stops at once");

  const dev3 = new FakeFM1(image, { unplugAfter: 2 });
  const e = await new Updater(dev3.access).install(image, APP).then(() => null, (x) => x);
  ok(e && e.code === "lost", "fm1ota.js: unplugged in step 1 -> error code 'lost'");
  const e2 = await new Updater({ inputs: new Map(), outputs: new Map() }).install(image, APP).then(() => null, (x) => x);
  ok(e2 && e2.code === "notfound", "fm1ota.js: no device -> error code 'notfound'");

  const other = new FakeFM1(image, { name: "Arturia MiniFreak" });
  const e3 = await new Updater(other.access).install(image, APP).then(() => null, (x) => x);
  ok(e3 && e3.code === "notfound" && other.served === 0 && /Arturia MiniFreak/.test(e3.detail),
    "fm1ota.js: a port of other gear is left alone; 'not found' lists it");
  ok(["FM-1", "JamesOS", "Felucca", "SLOOP", "MIDIIN2 (FM-1)", "USB-MIDI"].every((n) => FM1_PORT.test(n)) &&
     !["Arturia MiniFreak", "P-6", "Element", "IAC Driver Bus 1"].some((n) => FM1_PORT.test(n)),
    "fm1ota.js: FM1_PORT takes the FM-1's names, not other gear");

  const stockLoader = new FakeFM1(image);
  stockLoader.boot("ota-FM-1_015", "FM-1 Update");
  const e4 = await new Updater(stockLoader.access).resume(image).then(() => null, (x) => x);
  ok(e4 && e4.code === "foreign" && stockLoader.served === 0, "fm1ota.js: the official loader is not resumed without a product to check");
  const e5 = await validateStockPackage(new Uint8Array(STOCK_V15_SIZE)).then(() => null, (x) => x);
  ok(e5 && /official FM-1 V15/.test(e5.message), "fm1pkg.js: only the exact official V15 is accepted (SHA-256)");
}

/* ------------------------------------------------------------- the route (installer.js) --- */
const LOADERS = { app: APP_LOADER, move: "ota-FM-1_015", v16: "ota-FM-1_016" };
ok(firmwareKind("FM-1_015") === "official" && firmwareKind("FM-1_016") === "official-v16" && firmwareKind("FM-1_014") === "official-other" &&
   firmwareKind(APP) === "jamesos" && firmwareKind("FM-1_9263600") === "jamesos" && firmwareKind("FM-1_9263599") === "jamesos-1.0b" &&
   firmwareKind("FM-1_9262151") === "jamesos-1.0b" && firmwareKind("FM-1_9262150") === "jamesos-1.0a" && firmwareKind("FM-1_9262108") === "jamesos-1.0a" &&
   firmwareKind("FM-1_9673539") === "jamesos" && firmwareKind("FM-1_9673536") === "jamesos" && firmwareKind("FM-1_9673124") === "jamesos-1.0b" &&
   firmwareKind("FM-1_927") === "felucca" && firmwareKind("FM-1_900") === "felucca" && firmwareKind("FM-2_015") === "other" &&
   firmwareKind("FM-1_92621080") === "other" && firmwareKind("FM-1_967308") === "other",
   "installer.js: official, JamesOS 1.0 / 1.0b / 1.0a (this fork and upstream), SLOOP / Felucca and unknown identities");
ok(packageFor(APP) === "app" && packageFor("FM-1_9673539") === "app" && packageFor("FM-1_9262151") === "move" &&
   packageFor("FM-1_9673124") === "move" && packageFor("FM-1_015") === "move" && packageFor("FM-1_016") === "v16" &&
   packageFor("FM-1_9262150") === null && packageFor("FM-1_927") === null && packageFor("FM-1_014") === null && packageFor("FM-1_1234") === null,
  "installer.js: 1.0 gets the application, 1.0b and V15 m-bootloader with it, V16 its own package, the rest nothing");
ok(packageForLoader(APP_LOADER, LOADERS) === "app" && packageForLoader("OTA-FM-1_904", LOADERS) === "app" &&
   packageForLoader("ota-FM-1_015", LOADERS) === "move" && packageForLoader("ota-FM-1_016", LOADERS) === "v16" &&
   packageForLoader("ota-FM-1_900", LOADERS) === "app" && packageForLoader("ota-FM-1_927", LOADERS) === null &&
   packageForLoader("ota-FM-1_014", LOADERS) === null,
  "installer.js: each loader is finished with the package it carries; MIDI mode gets the application; SLOOP's is left alone");
ok(stockRoute(APP) === "midimode" && stockRoute("FM-1_9673539") === "midimode" && stockRoute("FM-1_9262151") === "install" &&
   stockRoute("FM-1_927") === "install" && stockRoute("FM-1_016") === "install" && stockRoute("ota-FM-1_900") === "resume" &&
   stockRoute("ota-FM-1_015") === "resume" && stockRoute("ota-FM-1_016") === "resume" && stockRoute("ota-FM-1_927") === "finish" &&
   stockRoute(APP_LOADER) === "finish",
  "installer.js: back to V15: JamesOS 1.0 through MIDI mode, the others with the firmware running");
ok(MIDI_MODE("ota-FM-1_900") && !MIDI_MODE("ota-FM-1_904") && OUR_LOADER({ text: APP_LOADER }) && !OUR_LOADER({ text: "ota-FM-1_015" }) &&
   totalReads(1024) === 76 && totalReads(1025) === 77,
  "installer.js: MIDI mode, loader family and progress total");

{ /* SLOOP -> official V15 -> this build with m-bootloader -> this build, each pass chosen as the page chooses it */
  const dev = new FakeFM1(image, { identity: "FM-1_927", loader: "ota-FM-1_900", finalIdentity: "FM-1_015" });
  const up = () => new Updater(dev.access);
  const found = async () => { const d = await up().find((id) => !/^ota-/i.test(id.model)); d.link.close(); return d.id.text; };
  const trail = [];
  trail.push(packageFor(await found()));                              /* SLOOP: no package, return to V15 */
  ok((await up().install(image, "FM-1_015")) === "FM-1_015", "route: SLOOP returns to the official V15");
  dev.loader = "ota-FM-1_015"; dev.finalIdentity = APP;
  trail.push(packageFor(await found()));
  ok((await up().install(image, APP, () => {}, { loader: LOADERS.move })) === APP, "route: the official V15 takes this build with m-bootloader");
  dev.loader = APP_LOADER;
  trail.push(packageFor(await found()));
  ok((await up().install(image, APP, () => {}, { loader: LOADERS.app })) === APP && dev.bad === 0, "route: an update on m-bootloader is the application");
  ok(eq(trail, [null, "move", "app"]), "route: the page offers nothing, then the package with m-bootloader, then the application");

  /* JamesOS 1.0 -> official V15: refused while it runs, written from MIDI mode, checked when back */
  ok(stockRoute(await found()) === "midimode", "route: JamesOS 1.0 is sent to MIDI mode for the official V15");
  dev.boot("ota-FM-1_900", "FM-1 Update");
  dev.finalIdentity = "FM-1_015";
  const st = [];
  const r = await up().resume(image, (k) => st.push(k), { product: "FM-1_015" });
  ok(r === true && dev.bad === 0 && st.at(-1) === "done", "route: MIDI mode takes the official V15 and the FM-1 comes back on it");

  /* an install with m-bootloader cut off in M-VAVE's loader is finished with the same package */
  const cut = new FakeFM1(image, { finalIdentity: APP });
  cut.boot("ota-FM-1_016", "FM-1 Update");
  const ota = await new Updater(cut.access).find((id) => /^ota-/i.test(id.model));
  ota.link.close();
  const which = packageForLoader(ota.id.text, LOADERS);
  const r2 = await new Updater(cut.access).resume(image, () => {}, { product: APP });
  ok(which === "v16" && r2 === true && cut.bad === 0, "route: a cut V16 install resumes in M-VAVE's loader with the V16 package");
}

console.log(failed ? `${failed} FAILED` : "all passed");
process.exit(failed ? 1 : 0);
