// SPDX-License-Identifier: GPL-3.0-only
//
// What the installer page does with the FM-1 it finds. JamesOS 1.0 runs from m-bootloader 3.0, as
// upstream's does, so the page has three packages of the same build:
//   app    the application, for an FM-1 already on m-bootloader (JamesOS 1.0, or m-bootloader's MIDI mode)
//   move   the application with m-bootloader, carried by M-VAVE's update loader, for an FM-1 on JamesOS 1.0b
//          or the official V15
//   v16    the same with the project store cleared, for an FM-1 on the official V16 only
// An FM-1 on JamesOS 1.0a, on another official version or on another community firmware (SLOOP,
// Felucca) first returns to the official V15.

// "official" (V15), "official-v16", "official-other" (any other official version), "jamesos" (1.0, on
// m-bootloader: this fork from build 3600, upstream from 3536), "jamesos-1.0b" (this fork 2151 to 3599,
// upstream FM-1_967 before 3536), "jamesos-1.0a" (this fork up to 2150, upstream's 2108), "felucca"
// (SLOOP, Felucca and their 9XX identities) or "other"
export function firmwareKind(text) {
  if (text === "FM-1_015") return "official";
  if (text === "FM-1_016") return "official-v16";
  if (/^FM-1_0\d\d$/.test(text)) return "official-other";
  const m = /^FM-1_9(26|67)(\d{4})$/.exec(text);
  if (m) {
    const build = Number(m[2]);
    if (m[1] === "67") return build >= 3536 ? "jamesos" : "jamesos-1.0b";
    return build >= 3600 ? "jamesos" : build >= 2151 ? "jamesos-1.0b" : "jamesos-1.0a";
  }
  if (/^FM-1_9\d\d$/.test(text)) return "felucca";
  return "other";
}

// The package to install on a running FM-1: "app", "move", "v16", or null when it must return to V15 first.
export function packageFor(text) {
  return { jamesos: "app", "jamesos-1.0b": "move", official: "move", "official-v16": "v16" }[firmwareKind(text)] || null;
}

// m-bootloader's MIDI mode (recovery menu, or by itself when the firmware does not start). It writes the
// application area of any package for this chip and keeps m-bootloader.
export const MIDI_MODE = (text) => /^ota-FM-1_900$/i.test(text);

// The package that finishes an update left in a loader: the one whose loader answers under this name
// (loaders: { app, move, v16 } from the page's metadata), the application in MIDI mode, else null.
export function packageForLoader(text, loaders) {
  const t = text.toLowerCase();
  for (const k of ["app", "move", "v16"]) if (loaders[k] && loaders[k].toLowerCase() === t) return k;
  return MIDI_MODE(text) ? "app" : null;
}

// The return to the official V15. "install": a running firmware that stages M-VAVE's loader (official,
// SLOOP, Felucca, JamesOS 1.0b and 1.0a). "midimode": JamesOS 1.0 refuses M-VAVE's loader, so the FM-1 must be
// started in m-bootloader's MIDI mode first. In a loader: "resume" for M-VAVE's own and for MIDI mode,
// "finish" for another community firmware's (finish that update first).
export function stockRoute(text) {
  if (/^ota-/i.test(text)) return /^ota-FM-1_0\d\d$/i.test(text) || MIDI_MODE(text) ? "resume" : "finish";
  return firmwareKind(text) === "jamesos" ? "midimode" : "install";
}

// Read requests of a whole install, for the progress bar: step 1 and the image in 512-byte reads.
export function totalReads(imageLength) {
  return 74 + Math.ceil(imageLength / 512);
}
