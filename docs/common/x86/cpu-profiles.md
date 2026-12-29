# The x86 processor's profiles

## What it is

`src/emulation/x86/cpu_profile.{h,cpp}`: processors of the time a hosted
program can be told it runs on. Each `x86::CpuProfile` holds the leaves
its `CPUID` answers, cut down to the features Reluva's
[processor](cpu.md) runs, and the clock it's taken to run at.
`x86::cpuProfiles()` lists them in the order a list offers them, and
`x86::findCpuProfile(id)` finds one by the [`cpu`](#used-by) setting's
value; it finds none for `legacy` (`x86::kLegacyCpu`) or an id no
profile has.

`Win32Process::setCpuProfile(profile, mhz)` gives the program one: it
sets `Cpu::cpuProfile`, which `CPUID`, `GetSystemInfo` and
`IsProcessorFeaturePresent` read when they run, writes the registry's
key for the processor, and sets the clock
[`timeStampFromClock`](windows.md#the-processor)
counts at: the profile's, or `mhz` where that isn't 0.

**Without a profile** (`legacy`, the default) every answer is the
default's: `CPUID` as [cpu.md](cpu.md#what-reluva-supports) has it, `GetSystemInfo` and `IsProcessorFeaturePresent` as
[windows.md](windows.md) has them, no key for the processor, and
`timeStampFromClock` at 1000 MHz. Records of the engine tests hash guest
memory, native addresses and instruction counts, so that's kept exactly:
`setCpuProfile` adds no native function, takes no memory, and writes none
of the program's. With a null profile, `mhz` sets only the clock
`timeStampFromClock` counts at.

## What Reluva supports

### The profiles

| `id` | Name | Vendor | Family, model, stepping | Clock (MHz) | Leaf 1's EDX | More leaves | Confidence |
|---|---|---|---|---|---|---|---|
| `pentium` | Pentium | GenuineIntel | 5, 2, 12 (0x52c: stepping cC0) | 133 | 0x00000111: FPU, TSC, CX8 | none | published |
| `pentium-mmx` | Pentium MMX | GenuineIntel | 5, 4, 3 (0x543: stepping xB1) | 200 | 0x00800111: and MMX | none | published |
| `pentium-pro` | Pentium Pro | GenuineIntel | 6, 1, 9 (0x619: stepping sB1, 256 KB of L2) | 200 | 0x00008111: FPU, TSC, CX8, CMOV | leaf 2 | published |
| `pentium-ii` | Pentium II | GenuineIntel | 6, 3, 4 (0x634: model 3, stepping C1, 512 KB of L2) | 266 | 0x00808111: and MMX | leaf 2 | published |
| `pentium-iii` | Pentium III | GenuineIntel | 6, 7, 3 (0x673: Katmai, stepping kC0, 512 KB of L2) | 500 | 0x03808111: and FXSR, SSE | leaf 2 | published; leaf 2 inferred |
| `pentium-4` | Pentium 4 | GenuineIntel | 15, 2, 7 (0xf27: Northwood, stepping C1, 512 KB of L2) | 2400 | 0x07888111: and CLFSH, SSE2 | leaf 2, 0x80000000 to 0x80000004 | published; leaf 2 and EBX inferred |
| `pentium-4-prescott` | Pentium 4 Prescott | GenuineIntel | 15, 3, 4 (0xf34: Prescott, stepping D0, 1 MB of L2) | 3000 | 0x07888111, and SSE3 in ECX | leaf 2, 0x80000000 to 0x80000008 | published; the leaves past 1 inferred |
| `k6` | AMD-K6 | AuthenticAMD | 5, 6, 2 (0x562) | 233 | 0x00800111: FPU, TSC, CX8, MMX | 0x80000000 to 0x80000005 | published; the stepping guessed |
| `k6-2` | AMD-K6-2 | AuthenticAMD | 5, 8, 12 (0x58c) | 350 | 0x00800111, as the K6's | 0x80000000 to 0x80000005, 3DNow! in 0x80000001 | published; the stepping guessed |
| `k6-iii` | AMD-K6-III | AuthenticAMD | 5, 9, 1 (0x591) | 450 | 0x00800111 | 0x80000000 to 0x80000006, 3DNow! | published; the stepping guessed |
| `athlon` | AMD Athlon | AuthenticAMD | 6, 4, 2 (0x642: Thunderbird, 256 KB of L2) | 1000 | 0x01808111: and CMOV, FXSR | 0x80000000 to 0x80000006, 3DNow!, its extensions and AMD's MMX | published; the stepping guessed |
| `athlon-xp` | AMD Athlon XP | AuthenticAMD | 6, 6, 2 (0x662: Palomino, as the XP 1800+) | 1533 | 0x03808111: and SSE | as the Athlon's | published; the leaves past 1 inferred |

- **Signatures and clocks.** Each family and model is in AP-485's Table 3
  and each stepping in the specification update for its part: Intel's
  242480-041 lists the Pentium's cC0 at 133 MHz and the Pentium MMX's xB1
  at 166, 200 and 233; 242689-035 the Pentium Pro's sB1 at 180 and 200, with
  256 KB of L2 among others; 243337-022 the Pentium II's C1 (model 3) at
  233, 266 and 300; 244453 the Pentium III's Katmai steppings, kC0 among
  them at 450 to 600 MHz (its signature 0x673 read in a copy of Intel's
  table); 249199 the Northwood Pentium 4's C1 (0xF27) at 2.4 GHz among
  others, and Intel's specification update for the Pentium 4 on 90 nm
  Prescott's D0 (0xF34) at 3 GHz. AMD's Table 23 gives the K6's signature as 0x56X,
  its data sheet (20695H) the X as the stepping, and neither a value:
  2 is a guess *(guessed)*. The data sheet's model 6 parts run at 166,
  200 and 233 MHz. Table 23 gives the K6-2 (model 8) and K6-III (model
  9) and Table 22 the Athlon (model 4) the same way, their steppings
  guessed too *(guessed)*; the K6-2 ran at 266 to 550 MHz and the K6-III
  at 400 and 450 (Wikipedia's K6-2 page, *Microprocessor Report* of March
  1999), and the Athlon model 4 at 1 GHz among others. AMD's 3.13 gives
  the Athlon XP's signature, 0x662 (Tables 3 and 10), and the XP 1800+ as
  1533 MHz with 256 KB of L2 (Table 13). Which listed clock each profile
  takes is Reluva's choice.
- **`pentium-mmx`** answers leaves 0 and 1 as the default does with
  `Cpu::reportMmx`, the signature included. The default answers every
  other leaf as leaf 1; the profile answers them by
  [Intel's rule](#leaves-it-hasnt).
- **Leaf 2** of the Pentium Pro and Pentium II are AP-485's Tables 8 and
  9, its examples for exactly those parts: EAX 0x03020101 (one pass,
  then TLB descriptors 01h, 02h and 03h), EBX and ECX 0, EDX 0x06040a42
  (TLB 04h, an 8 KB instruction cache 06h, an 8 KB data cache 0Ah, 256 KB
  of L2 42h) and 0x0c040843 (16 KB caches 0Ch and 08h, 512 KB of L2 43h).
  The Pentium III's Katmai has the same caches, 16 KB each and 512 KB of
  L2 off the die, so the Pentium II's leaf 2 *(inferred)*.
- **The Pentium 4s' leaf 1.** `EBX` holds the brand index (AP-485's
  table: 9, a Pentium 4, on Northwood; 0 on Prescott, which has a brand
  string instead), CLFLUSH's line in quadwords (8, 64 bytes) and one
  logical processor, with Hyper-Threading off *(inferred)*; the initial
  APIC id is 0. `EDX` adds CLFSH (bit 19) and SSE2 (bit 26) to the
  Pentium III's, and Prescott's `ECX` has SSE3 (bit 0) alone: MONITOR
  (bit 3) is left out, as `MONITOR` and `MWAIT` don't run.
- **Their leaf 2** is AP-485's descriptor table for their caches: 50h
  and 5Bh (the TLBs), an 8 KB data cache 66h (16 KB, 60h, on Prescott),
  the trace cache of 12K micro-operations 70h, no L3 40h, and 512 KB of
  L2 7Bh (1 MB, 7Ch) *(inferred)*.
- **Their extended leaves** are the SDM's (vol. 2A, `CPUID`): 0x80000000
  gives the highest, 0x80000004 on Northwood and 0x80000008 on Prescott;
  0x80000001 is 0 (no extended features before the 64-bit parts); 0x80000002
  to 0x80000004 the name, "Intel(R) Pentium(R) 4 CPU 2.40GHz" after 14
  spaces, right-justified in its 48 bytes as Intel's parts give it
  *(inferred)*. Prescott's 0x80000006 `ECX` is its L2 (1024 KB, 8-way,
  64-byte lines: 0x04006040), and 0x80000008 `EAX` its address sizes (36
  bits physical, 32 linear: 0x2024); 0x80000005 and 0x80000007 are 0.
- **Prescott's highest basic leaf** is 2, as with its BIOS's "Limit CPUID
  Maxval" on, which Windows NT 4.0 needs: the SDM (vol. 4,
  `IA32_MISC_ENABLE` bit 22) has leaf 0 then give 2 *(published)*; other
  sources say 3. So its leaves 4 and 5 aren't typed in.
- **The Pentium III's serial number** (bit 18, leaf 3) is off, as its
  BIOS setting could leave it, so its highest leaf is 2 *(inferred)*.
- **The K6's extended leaves** are AMD's Table 23, model 6: 0x80000000
  gives 0x80000005; 0x80000001 the signature 0x66X (the same stepping)
  and the extended features; 0x80000002 to 0x80000004 the name, "AMD-K6tm
  w/ multimedia extensions"; 0x80000005 EBX 0x02800140, ECX and EDX
  0x20020220, the L1 caches and TLBs. Its EAX, reserved, is 0.
- **The K6-2's and K6-III's leaves** are Table 23's: leaf 1 as the K6's
  (less PGE, bit 13, in the later K6-2s); 0x80000001 0x80800111 after the
  same cuts, with 3DNow! (bit 31); the names "AMD-K6(tm) 3D processor"
  and "AMD-K6(tm) 3D+ Processor"; 0x80000005 the K6's; the K6-III's
  0x80000006 `ECX` 0x01004220, its 256 KB of L2, 4-way, 32-byte lines.
- **The Athlon's** are Table 22's for model 4: leaf 1 0x0183F9FF and
  0x80000001 0xC1C3F9FF, less what isn't run, which keeps 3DNow! (31),
  its extensions (30) and AMD's MMX (22) in the latter; "AMD Athlon(tm)
  Processor"; 0x80000005 the L1 caches and TLBs (0x0408FF08, 0xFF18FF10,
  0x40020140 twice); 0x80000006 `EBX` 0x41004100 and `ECX` 0x01008140,
  256 KB of L2, 16-way (Table 21's 8h), 64-byte lines.
- **The Athlon XP's** leaf 1 adds SSE (bit 25), which AMD's 3.13 says
  every Athlon XP has once its BIOS turns it on; its name is Table 10's
  "AMD Athlon(tm) XP 1800+"; 0x80000001's signature 0x762, as Table 22's
  are leaf 1's with the family one more. AMD gives no other values for
  it, so the rest are the Athlon model 4's, with the same 256 KB of L2
  *(inferred)*.
- **Reserved registers** are 0: leaf 1's EBX and ECX on every profile,
  and the K6's reserved ones. AMD's rev. 3.13 says its reserved bits read
  as zero; AP-485 calls Intel's "Intel reserved" and gives no value
  *(guessed)*.
- **`ECX` isn't read:** no leaf of these processors has subleaves.
  `Cpu::reportMmx` isn't looked at under a profile.

### Leaves it hasn't

- **Intel's**, before the Pentium 4, take bit 31 of `EAX` as clear, and
  give a leaf above the highest basic one that one's data (Intel SDM
  vol. 1, 21.1.3). So 0x80000000 is answered as leaf 0: its `EAX` (1 or
  2) says there are no extended leaves, and AP-485's rule that bit 31 of
  `EAX` is clear beyond the highest leaf holds. Leaf 3, or 0x80000004, is
  the Pentium's leaf 1 and the Pentium Pro's leaf 2.
- **The Pentium 4's** have extended leaves: a basic leaf above the
  highest basic one, or an extended leaf above the highest extended one,
  gives the highest basic leaf's data (the SDM, vol. 2A, `CPUID`'s
  "invalid input"). Leaf 3, 0x80000005 on Northwood and 0x80000009 on
  Prescott are leaf 2.
- **AMD's** give zero in all four registers: AMD 20734 rev. 3.13, 2.1,
  which says so for a leaf above the highest standard or extended one.
  So the K6's leaf 2 (leaf 0 gives 1) and 0x80000006 (which Table 23
  calls undefined on model 6) are zero, as are every AMD profile's leaf 2
  and the leaf past its highest extended one.

### Only the features that run

A profile reports only what Reluva's processor runs, `kImplementedFeatures`:

- **FPU** (bit 0): the x87 unit;
- **TSC** (bit 4): `RDTSC`;
- **CX8** (bit 8): `CMPXCHG8B`;
- **CMOV** (bit 15): `CMOVcc`, and with the FPU's bit `FCMOVcc` and
  `FCOMI`, as AP-485's Table 5 defines it;
- **MMX** (bit 23): the Pentium MMX's instructions;
- **CLFSH** (bit 19): `CLFLUSH`;
- **FXSR** (bit 24) and **SSE** (bit 25): `FXSAVE` and `FXRSTOR`, and
  SSE with its MMX-register instructions ([cpu.md](cpu.md#what-reluva-supports));
- **SSE2** (bit 26): SSE2, with `LFENCE`, `MFENCE` and the MMX-register
  `PADDQ`, `PSUBQ` and `PMULUDQ`;
- in 0x80000001's `EDX` (`kImplementedExtendedFeatures`), as well as
  the bits it repeats from leaf 1: **AMD's MMX extensions** (bit 22),
  SSE's MMX-register instructions, prefetches and SFENCE, without SSE;
  **3DNow!** (bit 31) and **its extensions** (bit 30), as AMD 22466
  says to test them;
- **SSE3** (`ECX` bit 0, `kCpuidSse3`): its instructions but `MONITOR`
  and `MWAIT`; `FISTTP` runs on every processor, as before.

Intel's SDM places each where the profiles have it: `RDTSC` and
`CMPXCHG8B` from the Pentium on, MMX in the Pentium with MMX technology
and the Pentium II, `CMOVcc` and `FCMOVcc` in the P6 family (the Pentium
Pro and II), SSE in the Pentium III, SSE2 in the Pentium 4 and SSE3 in
its 90 nm parts (vol. 1, 2.1); 3DNow! from the K6-2, and its extensions
and AMD's MMX from the Athlon (AMD 21928 and 22466). The K6's are AMD's Table 23 values, 0x008001bf in leaf 1 and
0x008005bf in 0x80000001, less what's left out.

Left out are the bits a real part reports for what this processor hasn't:

- what an operating system uses (Table 5's VME, DE, PSE, MSR, PAE, MCE,
  APIC, MTRR, PGE, MCA, PAT, PSE-36), which no Windows program can use
  itself, and whose instructions (`RDMSR`, `WRMSR`) aren't implemented;
- SEP, `SYSENTER`: the Pentium Pro reports it but AP-485 (3.5) says it
  isn't to be used on that model, and it isn't implemented;
- the K6's SYSCALL (its extended bit 10), the K6-2's and Athlon's
  SYSCALL (bit 11), PGE (13) and the Athlon's PAT and PSE-36 (16, 17);
- FXSR on the Pentium II: the SDM has it come with the Pentium II family,
  and AP-485 added the bit to Table 5 in the revision that added the
  Pentium II's model 5. Whether model 3 reports it isn't known here; if
  it does, it's left out *(inferred)*.

The Intel documents read give the bits' meanings, not each part's leaf
1 value, so which of these each Intel part reports isn't listed here. A test runs
an instruction for every bit each profile reports
([checks](#sources-and-checks)).

### What Windows says

- **`GetSystemInfo`** (and `GetNativeSystemInfo`, the same function):
  `wProcessorLevel` is the family and `wProcessorRevision` the model in
  its high byte and the stepping in its low one, as Microsoft's
  `SYSTEM_INFO` page has it for an "Intel Pentium, Cyrix, or NextGen
  586". That the Pentium Pro's, the Pentium II's and the K6's take the
  same form *(inferred)*: the page's other forms are the 386's and the
  486's, made before `CPUID`. The page says the level is "defined by the
  CPU vendor"; that's the family `CPUID` gives *(inferred)*.
  `dwProcessorType` stays 586, `PROCESSOR_INTEL_PENTIUM`, the page's only
  value for x86 processors after the 486 *(inferred)*. The rest is as
  without a profile. Without one, the level is 6 and the revision 0.
- **`IsProcessorFeaturePresent`** (Windows XP's calls, `provideXpCalls`),
  by Microsoft's `PF_` values:
  - 1, the x87 emulated: the FPU bit clear;
  - 2, `CMPXCHG8B`: CX8; 3, MMX; 8, `RDTSC`: TSC;
  - 6, SSE (bit 25): the Pentium III's;
  - 10, SSE2 (bit 26): the Pentium 4s';
  - 7, 3DNow! (extended bit 31): the K6-2's, K6-III's and Athlons';
  - 13, SSE3, isn't Windows XP's, and 0;
  - 0, the Pentium's floating-point precision erratum: 0, as the x87
    here divides correctly; 9 (PAE) and 12 (data execution prevention)
    are the system's, and 0; anything else 0.

  The default gives 1 for 2 and 8, `reportMmx` for 3, and 0 for the rest,
  which is what a profile with the default's bits gives.
- **The registry.** `HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\CentralProcessor\0`
  holds, with a profile:
  - `~MHz`, a `REG_DWORD`: the clock, the one asked for if one was;
  - `VendorIdentifier`: leaf 0's vendor, "GenuineIntel";
  - `Identifier`: "x86 Family 6 Model 3 Stepping 4";
  - `ProcessorNameString`: the `CPUID` name, only for a profile that has
    one (the Pentium 4s and the AMD ones).

  Microsoft documents `HARDWARE\DESCRIPTION` as where the hardware
  recognizer's data on the processors goes, made again at each start.
  The values' names and forms aren't on a Microsoft page found: they're
  those of the exports Windows users post on Microsoft's Q&A, where a
  64-bit Windows writes "Intel64 Family 6 Model 42 Stepping 7"; "x86" for
  32-bit Windows is Microsoft's name for that architecture in
  `SYSTEM_INFO` *(guessed)*. The key's other values (`FeatureSet`,
  `Configuration Data`, the microcode's `Update Signature`) aren't
  written. Windows 95 to Me may keep it otherwise *(guessed)*; it's the
  same under every
  [Windows version](windows.md#what-doesnt-follow-the-version). Without
  a profile, there's no `HARDWARE` key at all.
- **What doesn't follow the profile:** `QueryPerformanceFrequency`
  (1,000,000) and its counter, `GlobalMemoryStatus`, and Direct3D's
  devices, which list the same under any profile
  (`src/emulation/x86/directx/d3d5.cpp`). `IsProcessorFeaturePresent`
  is one of Windows XP's calls: a process without them hasn't got it,
  profile or none.

### The clock

[`timeStampFromClock`](windows.md#the-processor)
counts `cpuMhz()` × 1000 a millisecond: the profile's clock, the one
asked for, or 1000 without either. It reads the clock each time `RDTSC`
runs, so it and `setCpuProfile` can come in either order. Without
`timeStampFromClock`, `RDTSC` counts the instructions run, profile or
none. The SDM has the P6 family's counter go up once a processor clock
(vol. 3B, 20.17), which a count by milliseconds stands in for; AP-485
asks programs to measure the clock that way, not to assume one from the
family.

### Processors not offered yet

A profile is offered only when everything it reports runs. These need
more of the processor first:

| Processor | Needs |
|---|---|
| Pentium II models 5 and 6, Celeron | nothing more, as `FXSAVE` and `FXRSTOR` run: their leaves are still to be typed in |
| Pentium 4 with Hyper-Threading, Prescott's leaves 4 and 5 | `MONITOR` and `MWAIT`; two logical processors, which a process here can't see |
| Athlon models 1 and 2, Duron | nothing more: their leaves, in AMD's Table 22, are still to be typed in |
| Athlon 64 | nothing for 32-bit programs but its leaves, from AMD's later CPUID document, with long mode left out *(inferred)* |

## Sources and checks

- **Where the facts come from:**
  - Intel's *AP-485: Intel Processor Identification and the CPUID
    Instruction*, order 241618, revisions -011 (December 1998: Tables 3,
    5, 8 and 9, section 3.5) and -036 (August 2009);
  - Intel's *Software Developer's Manual*, 253665-093US (vol. 1: 2.1,
    21.1.3, 10.5, chapter 9's MMX), 253666-093US (vol. 2A: `CPUID`,
    `CMOVcc`, `CMPXCHG8B`, `FCMOVcc`) and the combined volumes (vol. 3A
    2.8.9 and vol. 3B 20.17 on `RDTSC`);
  - Intel's specification updates: the Pentium's (242480-041), the
    Pentium Pro's (242689-035), the Pentium II's (243337-022), the
    Pentium III's (244453), the Pentium 4's (249199) and the Pentium 4's
    on 90 nm (read in a copy, for SL79K's D0 at 3 GHz);
  - Intel's SDM volume 4 on `IA32_MISC_ENABLE`, and Geoff Chappell's
    page on it, for "Limit CPUID Maxval";
  - AMD's *AMD Processor Recognition*, 20734 revision R (June 2000:
    Tables 21, 22 and 23) and 3.13 (December 2005: 2.1, Tables 3, 4, 10
    and 13), and the AMD-K6's data sheet (20695H/0, March 1998);
  - AMD's *3DNow! Technology Manual* (21928G/0, March 2000) and *AMD
    Extensions to the 3DNow! and MMX Instruction Sets* (22466D/0, March
    2000), for which bits name what;
  - for the K6-2's and K6-III's clocks, Wikipedia's AMD K6-2 page and
    *Microprocessor Report* (8 March 1999);
  - Microsoft's pages on `SYSTEM_INFO`, `IsProcessorFeaturePresent`, and
    Windows Server 2003's `HARDWARE\DESCRIPTION`, on learn.microsoft.com.
- **How it's checked:** `tests/common/cpu_profiles.cpp`
  (`common.unit.cpu_profiles`):
  - **The default, pinned:** `CPUID`'s leaves 0, 1 to 4, 0x80000000,
    0x80000001, 0x80000004 and 0xffffffff with three values of `ECX`,
    with and without `reportMmx`, interpreted, by the cache and by its
    native code, each counted as one instruction; `GetSystemInfo`'s 36
    bytes; `IsProcessorFeaturePresent` 0 to 24 with and without MMX; no
    `HARDWARE` key; `RDTSC` counting instructions, and
    `timeStampFromClock`'s count at 0, 5 and 6 ms, within a millisecond,
    held at its end, and past 32 bits.
  - **Each profile:** its list and ids; every leaf, typed from the
    sources, with `ECX` and `reportMmx` set either way; the leaves it
    hasn't; its vendor, identifier and name; that it reports only
    `kImplementedFeatures`, and an instruction run for each bit it
    reports (`FLD1`, `RDTSC`, `CMPXCHG8B`, `CMOVE` with `FCMOVB` and
    `FCOMI`, `PADDB` with `EMMS`, `FXSAVE` with `FXRSTOR`, `XORPS` with
    `ADDPS`, `CLFLUSH`, `PXOR` with `ADDPD` and `PADDQ`), and SSE3's
    `HADDPS`, `MOVDDUP` and `LDDQU` exactly where `ECX` reports it, and
    AMD's MMX (`PSHUFW`, `SFENCE`, `PREFETCHNTA`), 3DNow! (`FEMMS`,
    `PFADD`, `PREFETCH`) and its extensions (`PSWAPD`) exactly where
    0x80000001 reports them, AMD's MMX also with SSE, as the default's are in
    `common.unit.x86`; `GetSystemInfo`, `GetNativeSystemInfo`,
    `IsProcessorFeaturePresent` and the registry's values as the program
    reads them.
  - **The clock:** `RDTSC` at the profile's clock and at one asked for,
    with `setCpuProfile` before and after `timeStampFromClock`; a clock
    with no profile.
  - **Nothing added:** with `setCpuProfile` (a profile or none), the
    next function provided gets the address it would have without, before
    and after Windows XP's calls; the memory free and every byte of
    memory are the same.
- **Confidence:** published unless marked.

## Used by

The launcher offers a profile and a clock, the *Processor* and
*Processor Clock (MHz)* settings (`cpu` and `cpu_mhz`), under each page's
*Advanced* heading, each processor's tooltip naming its vendor, family,
model, stepping and the features CPUID reports, for the games
whose hosts run their whole program on Reluva's own Windows stand-ins
([launcher-integration.md](../../launcher-integration.md#options),
`src/engines/hosted_machine.h`). Each host gives them to `setCpuProfile`
as soon as it makes the process, and leaves the call out where neither
is set, so unset nothing changes. A clock of 0 is the default, as an
empty one is: in a game's settings, where an empty field takes a clock
set for all the engine's games, 0 gives the default over it.
`common.unit.hosted_machine` checks the rows and how the settings and
the tools' `-cpu` and `-mhz` are read, and `gui.unit.labels` that the
engines below, and only those, offer them. How each game plays under a
profile, or at another clock, hasn't been tried.

- **`legoisland`**, **`netimmerse`** (LEGO Alpha Team), **`scoobydoo`**
  (Jinx at the Sphinx) and **`windows`** (each game by its
  [record](../../engines/windows/records.md)) count `RDTSC` by the process's clock
  ([`timeStampFromClock`](#the-clock)): the clock sets how fast it
  counts, profile or none, and with a profile the registry's `~MHz` too
  ([LEGO Island](../../engines/legoisland/systems/running.md#in-reluva),
  [LEGO Alpha Team](../../engines/netimmerse/games/legoalphateam/systems/options.md#in-reluva),
  [Jinx at the Sphinx](../../engines/scoobydoo/games/jinx/systems/running.md#playing-it),
  [the `windows` engine](../../engines/windows/README.md#using-it)).
  Alpha Team times the processor by it
  ([camera.md](../../engines/netimmerse/games/legoalphateam/systems/camera.md)),
  so its recommended detail follows the clock *(inferred)*; whether LEGO
  Island, Jinx at the Sphinx and Flight Unlimited's demo read `RDTSC`, `CPUID` or the registry's
  key at all hasn't been looked into.
- **`sith`** (Jedi Knight and Mysteries of the Sith) leaves `RDTSC`
  counting the instructions run: the clock reaches only the registry's
  `~MHz`, and without a profile it changes nothing
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md#in-reluva)).
- **Not offered:** the Need for Speed host has its own `GetSystemInfo`
  and `IsProcessorFeaturePresent`, and counts `RDTSC` at its own 300 MHz
  (`src/engines/nfs/host/game_host.cpp`; why, in
  [NFS III's plan](../../engines/nfs/games/nfs3/PLAN.md)), none of which
  `setCpuProfile` changes, so a profile would reach only `CPUID` and the
  registry's processor key.
  Ultimate Yahtzee's host answers `GetVersion` and `GetVersionExA`
  itself, as Windows 95, which a Windows version doesn't change
  ([windows.md](windows.md#what-doesnt-follow-the-version)), though it
  would change how the program's modules are loaded. A profile would
  reach its `CPUID`, `GetSystemInfo` and the registry's processor key,
  but the three rows come together, so it's offered none. The engines
  whose own code plays the game, with only some of its DLLs hosted
  (`idtech3`, `awe`), don't offer it either.
