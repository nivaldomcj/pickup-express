# Ground-truth VM (Windows XP)

The original game runs in a Windows XP VM, used as the reference for everything
the port must reproduce (rendering, timing, audio, menus, saves, network).
The Mac (Apple silicon) can't run XP at usable speed, so the VM lives on a
separate x86 laptop and is driven from the Mac over VNC and SSH.

## Host

| Item | Value |
|---|---|
| Machine | A laptop, Windows 11 x64, wired Ethernet |
| Hypervisor | VMware Workstation 26.0.1 (build 25688693) |
| Host IP | `<laptop-ip>` (static, set on the Ethernet adapter) |
| Host changes | VMware only, plus two inbound firewall rules (below). Nothing else installed on Win11. |

**Hyper-V must be off on the host.** With Hyper-V (or anything else that starts
the Windows hypervisor) active, VMware runs on top of it instead of its own
monitor, and the XP guest's audio played choppy and at about 0.25× speed.
Guest-side fixes did nothing (see [Audio](#audio)). Fix applied on 2026-11-25:
uninstall VMware, disable Hyper-V, Virtual Machine Platform, Windows Hypervisor
Platform, Windows Sandbox, WSL2 and Memory integrity (Core isolation / VBS),
reboot, reinstall VMware. Checks:

- `bcdedit /enum | findstr hypervisorlaunchtype` → `Off` or nothing
- `msinfo32` → "Virtualization-based security: Not enabled"
- the VM's `vmware.log` → `Monitor Mode: CPL0` (native). `ULM` means it's still on Hyper-V.

If guest audio or timing breaks again, check the host first: Windows updates,
WSL or Memory integrity can turn the hypervisor back on.

## Network

The LAN's router offers no DHCP reservations, so both machines use fixed addresses:

| Machine | Address | How |
|---|---|---|
| Mac | `<mac-ip>` | macOS "Using DHCP with manual address" (Wi-Fi, private address "Fixed"). On 2026-12-04 (7.7) Wi-Fi was found on plain DHCP with another address: the Windows 11 laptop's SSH forwards (`2222`-`2228`) timed out from the Mac while VNC `5901` still answered. The rules below admit only `<mac-ip>`; with the manual `<mac-ip>` set again, they answered at once |
| laptop | `<laptop-ip>` | manual IPv4 on Ethernet |
| XP guest (VM1) | `<vm1-ip>` | static, VMnet8 NAT subnet `<vmnet8-subnet>`, gateway/DNS `<vmnet8-gateway>`; computer name `vm-xp1` |
| XP guest (VM2) | `<vm2-ip>` | the clone of VM1 (2026-12-03, for network play, milestone 7): same subnet, gateway and DNS; computer name `vm-xp2` |
| XP guests (VM3-VM7) | `<vm3-ip>`..`<vm7-ip>` | clones of VM2 (2026-12-03, for the seven-player test, 7.2.6): computer names `vm-xp3`..`vm-xp7` |

The VM is never exposed beyond the LAN:

| Path | Port | Restriction |
|---|---|---|
| VNC (VMware built-in, per-VM setting in the `.vmx`) | laptop `5901` | Win11 firewall rule "XP VM - VNC (Mac only)", remote `<mac-ip>` |
| SSH via VMnet8 NAT port forward → `<vm1-ip>:22` | laptop `2222` | Win11 firewall rule "XP VM - SSH (Mac only)", remote `<mac-ip>`; XP firewall allows 22 only from `<vmnet8-subnet>` and `<mac-ip>` |
| VM2's VNC | laptop `5902` | per-VM setting in its `.vmx` |
| VM2's SSH via VMnet8 NAT port forward → `<vm2-ip>:22` | laptop `2223` | Win11 firewall rule "XP VM2 - SSH (Mac only)" (made with `New-NetFirewallRule ... -LocalPort 2223 -RemoteAddress <mac-ip>`; the firewall window cannot copy a rule); the XP firewall rule came with the clone |
| VM3-VM7's VNC | laptop `5903`-`5907` | per-VM setting in each `.vmx`; each VM needs its own port (on one shared port only the first VM to start listens) |
| VM3-VM7's SSH via VMnet8 NAT port forwards → `<vm3-ip>`..`<vm7-ip>:22` | laptop `2224`-`2228` | Win11 firewall rules "XP VM3 - SSH (Mac only)" .. "XP VM7 - SSH (Mac only)", remote `<mac-ip>` (2026-12-03, one `New-NetFirewallRule` per port in a `3..7 \| ForEach-Object` loop); until they existed the forwarded ports looked closed from the Mac |
| The game's UDP port via VMnet8 NAT port forward (UDP) → `<vm1-ip>:19900` (VM1 only) | laptop `19900` | Win11 firewall rule "XP VM - Pickup UDP (Mac only)", remote `<mac-ip>`, UDP (2026-12-04, milestone 7.6). VM1's XP firewall exceptions for the game (PickupExpressOriginal `C:\PickupRec\Pickup.exe`, PickupExpressOurs `C:\PickupStandalone\Pickup.exe`) were `LocalSubNet` only and dropped the forwarded datagrams; widened to `LocalSubNet,<mac-ip>` with `netsh firewall set allowedprogram ... scope = CUSTOM addresses = LocalSubnet,<mac-ip>/255.255.255.255`. The Mac's broadcasts reach the Windows 11 laptop's 19900 too and are forwarded (the Windows 11 laptop is on the Mac's LAN) |
| The Windows 11 laptop itself (OpenSSH server, the Windows capability `OpenSSH.Server`) | laptop `22` | the built-in rule `OpenSSH-Server-In-TCP`, remote `<mac-ip>`, all profiles (2026-12-05, milestone 8.3.3). The user's normal admin account `<user>` (chosen over a separate test account: the user reuses this SSH for other projects); the Mac's key `.vm/test_ed25519` is in `C:\ProgramData\ssh\administrators_authorized_keys` (admin accounts read only that file; its ACL set with the group SIDs `*S-1-5-32-544` and `*S-1-5-18`, which work on any Windows language); SSH shell PowerShell 5.1 (`HKLM:\SOFTWARE\OpenSSH\DefaultShell`); sessions are elevated. Windows 11 Pro build 26300, en-GB, tar.exe present, no hypervisor. `ssh -i .vm/test_ed25519 -o IdentitiesOnly=yes -o UserKnownHostsFile=.vm/known_hosts <user>@<laptop-ip>` |
| The installed port's game on the Windows 11 laptop (`D:\PickupExpressTest\out\pux-game.exe`) | UDP, any port (a client) | Win11 firewall rule "PickUp Express port (Mac only)": inbound UDP to that program from `<mac-ip>` only (2026-12-05, 8.3.3). It cannot host on 19900 while VMware's forward to VM1 is set: `vmnat` binds `0.0.0.0:19900` even with no VM running |
| The installed PUE1 game on the Windows 11 laptop (`D:\PickupExpressTest\sv\out\PickUpExpress.exe`, 10.4.7) | UDP | Win11 firewall rule "PickUp Express native (XP VMs subnet)": inbound UDP to that program from `<vmnet8-subnet>` only (2026-12-08, the user's OK), so the original on a VM can reach a native game hosting on the laptop. **It cannot host yet:** VMware's NAT service holds the laptop's UDP 19900 for the forward to VM1 above, so the game's bind fails (`bind ... :19900 = -1` in `pux-net.log`) |
| The Debian 13 amd64 test VM's VNC (VMware built-in) | laptop `5908` | Win11 firewall rule for 5908, remote `<mac-ip>`; the VM itself is bridged at `<x64debian-ip>` ([dev-environment.md](dev-environment.md#agent-profiles)) |

VMware NAT keeps the Mac's source address (Bitvise logs connections from
`<mac-ip>`), which is why the XP firewall rule lists it.

**Two VMs (milestone 7):** VM1 uses the Windows XP silver theme and VM2 the blue one, so a
screenshot shows which is which (the guest table's "Look" row was VM1's before the clone).
The two see each other on VMnet8, but each one's XP firewall blocks ping and NetBIOS
(UDP 137), so `ping -a` (reverse name lookup) finds no name either way (checked
2026-12-03). The original game's join uses that lookup
([network-protocol.md](../game/network-protocol.md#quirks)). `tools/vm/xp.sh` reaches VM2 with
`XP_PORT=2223`.

**Seven VMs (7.2.5, 2026-12-03):** VM3-VM7 are clones of VM2 for a session with the game's six
human players and a seventh that is refused. All seven run with 2 GB and 2 cores on the Windows 11 laptop
(64 GB, i7-11800H; about 22.5 GB in use with all seven idle). `tools/vm/xp.sh` reaches VM*n*
with `XP_PORT=` 2221 + *n*. The clones came with VM2's pxrec (`C:\PickupRec\DINPUT.dll`,
63,488 bytes), batch files, firewall exceptions and settings backup. Driving seven games live over
VNC (net7, 2026-12-03): a game left on its main menu soon starts the attract-mode trailer (a
demo race; Escape returns to the menu), so each client goes straight to the server list;
with all seven running the menus draw at about 6-12 frames a second, and keys sent during a
menu transition are lost, so check the screen before each step.

Both VMs allow the game through XP's firewall on the VMnet8 subnet only (2026-12-03, so the
"unblock?" dialog never covers a game): `netsh firewall add allowedprogram program=<exe>
name=<name> mode=ENABLE scope=SUBNET` for `C:\PickupRec\Pickup.exe` (PickupExpressOriginal)
and `C:\PickupStandalone\Pickup.exe` (PickupExpressOurs); `netsh firewall delete
allowedprogram <exe>` undoes it. A Mac on the LAN is outside that scope (7.5).

**Name lookup between the VMs** (2026-12-03, after the first capture showed joins failing
without it): every VM's `hosts` file (`%SystemRoot%\system32\drivers\etc\hosts`; VM1's and
VM2's original kept as `hosts.before-7.2.3`, each VM's two-name version as
`hosts.before-7.2.5`) lists `<vm1-ip> vm-xp1` .. `<vm7-ip> vm-xp7`;
Windows uses them for reverse lookups too, so `ping -a` and the game's `gethostbyaddr`
find the names.

Optional hardening not applied: disable the "VMware Authd Service (private)"
inbound rule on the Windows 11 laptop (remote console ports 902/912, not used).

## Guest

| Item | Value |
|---|---|
| OS | Windows XP Professional SP3, en-US (5.1.2600) |
| Updates | Legacy Update, all high-priority updates (10 rounds). Declined: POSReady 2009 updates, Microsoft Security Essentials, Windows Live Essentials (hidden). |
| Consequence | No TLS 1.2 (only POSReady's KB4019276 adds it), so IE can't open most HTTPS sites. Files come from the Mac instead (below). |
| Security | XP firewall on, no antivirus (it would flag debuggers and drop-in DLLs), Automatic Updates off |
| CPU / RAM | 1 socket × 4 cores, 4 GB until 2026-12-03; since then 2 cores and 2 GB on each of the seven VMs |
| Display | VMware SVGA II, 3D acceleration on (DirectDraw/Direct3D enabled in dxdiag; "AGP texture acceleration: not available" is normal), 1024×768 32-bit, Autofit Guest off |
| OpenGL | VMware Tools' `vmwogl32.dll` (2016): "Gallium 0.4 on SVGA3D", OpenGL 2.1 Mesa 10.0. `wglSwapIntervalEXT` is accepted but ignored (no vsync). Used by `gtModern.dll` ([gtmodern.md](../port/gtmodern.md)) |
| Look | Windows Classic theme, black background, font smoothing off (crisper VNC screenshots, ~14–30 KB each) |
| Sound | Creative AudioPCI (ES1371) — VMware's virtual card with XP's built-in WDM driver 5.2.3633 |
| DirectX | XP's built-in 9.0c. The game only imports DirectDraw, Direct3D 7/8, DirectInput and DirectSound, so no redistributable is needed. The game installer's own DirectX 8.1 update is declined. |
| Login | Account `<user>` with a password (XP refuses network logons to blank-password accounts); autologon on |

## Access from the Mac

- **VNC:** MCP servers `vnc-laptop-vm-x86winxp-1` .. `-7` (`@hrrrsn/mcp-vnc`, entry
  `dist/index.js`) → `<laptop-ip>:5901` .. `5907`, VM1-VM7 (VM2-VM7 added 2026-12-03).
  Until 2026-12-05 they were named `vnc`, `vnc2` .. `vnc7`: older notes and commits use
  those names. The scheme is `vnc-<machine>[-vm-<arch><os>]`
  ([dev-environment.md](dev-environment.md#agent-profiles)).
  Screenshots come back at the guest's resolution (1024×768 desktop, 640×480 in game),
  so clicks map 1:1.
- **SSH/SFTP:** Bitvise SSH Server in the guest; Mac side uses a private ssh config
  (own `known_hosts`, `ControlMaster`). See [dev-environment.md](dev-environment.md).
  **Start the game (any program with a window) from the desktop session** (Run box over
  VNC): Bitvise terminates an SSH command's job, children included, when the command
  returns, so a game launched over SSH dies within seconds ([replay.md](replay.md#on-the-xp-vm)).

VNC typing quirks (the MCP's `type_text`):

- uppercase letters arrive lowercase; shifted symbols are fine. Windows paths and
  commands don't care; HTTP verbs etc. need `ucase("get")` tricks.
- In XP's Run box, Ctrl+A doesn't select all: use End, Shift+Home, Delete.
- A console window in QuickEdit selection mode pauses the program writing to it
  (the Bitvise installer "hung" until Escape was pressed).
- Always screenshot before typing: a popup (e.g. Bitvise's feedback form after
  uninstall) can steal the keystrokes.

Over SSH (Bitvise runs `cmd /c`):

- a command line starting with a quoted path loses its quotes: `cd /d "dir" & prog.exe` instead.
- `%var%` set on the same line expands before `set` runs.
- programs started from SSH die with the session; start long-running GUI tools
  (Process Monitor, timer helpers) from the desktop via VNC.

## Installed software

All have a desktop shortcut (created by `c:\tools\mkshortcuts.vbs`). Installers
are kept in `c:\tools\dl`. Sources and SHA-256 were recorded when downloaded.

| Tool | Version | Where | Notes |
|---|---|---|---|
| Bitvise SSH Server | 9.66 Personal Edition | `C:\Program Files\Bitvise SSH Server` | Last version for XP (9.68 dropped it). Personal Edition is free for non-commercial personal use; the unattended install (`-defaultInstance -acceptEULA`) gives a 30-day evaluation instead, so it was installed interactively. Easy settings: only Windows account `<user>` may log in; Windows Firewall left alone. |
| 7-Zip | 26.06 x86 | `C:\Program Files\7-Zip` | Silent install `/S` |
| OllyDbg | 1.10 | `c:\tools\ollydbg` | |
| x64dbg (x32dbg) | snapshot 2025-03-15 | `c:\tools\x64dbg\release\x32` | Last build from the XP-capable toolchain; shows an "unsupported OS" notice, then works |
| Process Explorer | 16.05 | `c:\tools\procexp` | Last for XP (16.10 is Vista+) |
| Process Monitor | 3.20 | `c:\tools\procmon` | Last for XP (3.31 is Vista+) |
| Dependency Walker | 2.2.6000 | `c:\tools\depends` | |
| API Monitor | v2 Alpha-r13 | `C:\Program Files\rohitab.com\API Monitor` | use `apimonitor-x86.exe` |
| Virtual CloneDrive | 5.5.3.0 | `C:\Program Files\Elaborate Bytes\VirtualCloneDrive` | Signed (Elaborate Bytes); XP shows a "not Windows Logo tested" driver prompt. Mounts CloneCD `.ccd/.img/.sub` **with audio tracks**. CLI: `vcdmount.exe /d=0 <image.ccd>` |
| Our helpers | — | `c:\tools` | `mcicd.exe` (MCI CD check), `clipsave.exe` (clipboard text → UTF-8 file), `get.vbs` (HTTP download). Source in `tools/xp/`, `tools/vm/`. `gtmodern.bat` / `gtd3d.bat` start the game with `-driver gtModern` / `gtDirect3D` (contents in [gtmodern.md](../port/gtmodern.md#windows-xp-vm-ground-truth)). |

Bitvise's Control Panel was removed from logon (HKCU `Run` value
"Persistent BvSshServer Control Panel"), so its connection popups don't cover the
game. The SSH service is unaffected.

## Tracing recipes

**Process Monitor** (file/registry activity): start from the desktop (Run box),
not over SSH:

```
c:\tools\procmon\procmon.exe /accepteula /quiet /minimized /backingfile c:\snap\<name>.pml
  … run the scenario …
c:\tools\procmon\procmon.exe /terminate
c:\tools\procmon\procmon.exe /accepteula /quiet /openlog c:\snap\<name>.pml /saveas c:\snap\<name>.csv
```

**API Monitor** (API calls with parameters): tick the API groups in the API Filter
tree (Graphics and Gaming → DirectX: Direct3D, DirectDraw, DirectX Input; Audio and
Video → Legacy: DirectSound, Windows Multimedia; Data Access and Storage → Local File
Systems; Networking → Windows Sockets 2), then "Monitor New Process" with the game's
folder as "Start in". Save with File → Save As (`.apmx86`). For text: click a row in
Summary, right-click → Select All, Ctrl+C, then run `c:\tools\clipsave.exe c:\snap\<name>.txt`
from the Run box. Turn off API Monitor's "Process Starting" notifications
(Explorer keeps spawning `verclsid.exe`).

Copy results to the Mac with `tools/vm/xp.sh get /C/snap/<file> captures/`
(`captures/` is git-ignored).

Rejected: WinCDEmu (no audio tracks), DAEMON Tools Lite 4.x+ (adware, SPTD),
Alcohol 52% (bundles), DAEMON Tools 3.47 (unsigned; kept as fallback only).

## Audio

Symptom: choppy audio at ~0.25× speed (Volume Control beeps, WAV and MP3 all affected).

| Tried | Result |
|---|---|
| ES1371 virtual card (already the default for XP) | — |
| Hold the guest timer at 1 ms (`tools/xp/timer1ms.exe`, measured 0.976 ms) | No effect. Removed: it would also change the game's timing. |
| Ensoniq driver swap, VMAudioFixTray, SetTimerService | Not tried; reported not to help on Workstation 17+ ([VMware community thread](https://communities.vmware.com/t5/VMware-Workstation-Pro/Windows-XP-guest-sound-distortion-workstation-17-X/td-p/2949679), via Wayback) |
| **Disable Hyper-V on the host, reinstall VMware** | **Fixed** — normal speed, no crackle |

### The Debian VM's sound

The Debian 13 amd64 test VM on the Windows 11 laptop (GNOME, PipeWire 1.4, WirePlumber
0.5.8) was silent, then clicked, then scratched (2026-12-11, 10.8.4). Three causes, none of
them the game's, found one after the other:

| Symptom | Cause, and how it was found | Fix |
|---|---|---|
| no sound at all in the VM (Firefox, GNOME's settings, the game) | Windows' volume mixer had one "VMware Workstation VMX" entry per running VM, the Debian VM's at **1 %**, its slider gray (Windows only lets an app's slider move while that app plays). The guest was fine: PipeWire's sink unmuted at 99 %, the AC97 mixer at 100 %, the card taking samples at 48,000 a second | raise that entry to 100 % in Settings → System → Sound → Volume mixer while the VM plays |
| sound stops again, the game sluggish | with no `sound.virtualDev` in its `.vmx`, VMware gives the VM an emulated **Ensoniq ES1371**. Any sound through it slowed the whole VM: a hidden race (`express-end.txt`, the game's sound off) ran at 59-60 fps alone and at 49-56 fps while a plain tone played through PipeWire; the card fell into underruns (`/proc/asound/card0/pcm0p/sub0/status`: `XRUN`) | power the VM off, add `sound.virtualDev = "hdaudio"` to its `.vmx` (the old one kept as `.vmx.pre-hdaudio`), power on: Debian sees "VMware HD Audio Controller" (`snd_hda_intel`). The new sink starts at 40 % |
| clicks and scratches on the HD Audio card | PipeWire's output underran about 4 times a second (`pw-top`'s ERR column, 412 → 427 in 4 s of a plain tone): its timer-based scheduling too tight for an emulated card | more ALSA headroom, in the VM's user config: `~/.config/wireplumber/wireplumber.conf.d/50-vm-audio.conf` with `monitor.alsa.rules` matching `~alsa_output.*` and `api.alsa.headroom = 8192, api.alsa.period-size = 1024`, then `systemctl --user restart wireplumber pipewire pipewire-pulse`. A tone: 0 errors. A hidden race with sound: 59-60 fps throughout, 10 underruns in 80 s |

`speaker-test` clicks on any card: it stops and starts the stream at every channel switch.
Test with `pw-play` of a steady WAV instead. Starting a VM from SSH (`vmrun start ... gui`)
fails ("There was an error in communication"): Workstation opens the VM's window only from
the desktop session, so the user powers it on; `vmrun stop ... soft` over SSH works.

## CD audio (game music)

The game plays its music from the CD's audio tracks through MCI (`mciSendCommand`,
`cdaudio`), and MCI's default `cdaudio` device is the **first** CD drive.

- The disc image is the Internet Archive CloneCD dump (byte-identical data track to
  the PT-BR CD, with audio tracks 2–7; see [archives.md](../original/archives.md)), copied to
  `c:\images\pickupexpress\pickupexpress.{ccd,img,sub}` and mounted with Virtual CloneDrive.
- VMware's own CD drive (with the VMware Tools ISO) was `D:` and Virtual CloneDrive
  `E:`, so on the first run the game probed `D:` and played **no music**.
- Fix, inside XP with `diskpart`: VMware CD → `Z:`, Virtual CloneDrive → `D:`.
  `mcicd.exe` (no drive argument) then lists 7 tracks, and the music plays in the menu.
- To undo: `diskpart`, `select volume N`, `remove letter=X`, `assign letter=Y`.
  The letters survive reboots.
- **Remount at boot:** Virtual CloneDrive settings → "Automount last Image"
  (`HKCU\Software\Elaborate Bytes\VirtualCloneDrive\AutoMount` = 1). Saving that
  dialog while nothing is mounted clears `…\0\LastMountedFile`, so mount the image
  again afterwards: `vcdmount.exe /d=0 c:\images\pickupexpress\pickupexpress.ccd`.
  Verified after a reboot: `D:` = `PICKUP_EXPRESS`, 7 tracks.
- **CD autorun off** (`HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer\NoDriveTypeAutoRun`
  = `0xB5`; XP default `0x91` stays in HKCU, HKLM wins), so the game's launcher doesn't
  pop up at every logon. The game itself doesn't need autorun.

**PUE1 (the Swedish release, 10.4.3, VM1 since 2026-12-07).** Its image is BIN/CUE, and
Virtual CloneDrive mounts CloneCD images, not `.cue` ("Can't mount …cue!"). So
`tools/cue2ccd.py <image.cue> <out> pue1` writes it as CloneCD: the `.img` with every
sector from LBA 0 (the cue's 2 s `PREGAP` before track 2, not stored in the BIN, written as
150 silent sectors, so the later tracks move by 150), a `.sub` with the P and Q channels
(position and CRC; the CRC checked against PT-BR's dump) and the `.ccd` (its TOC as the PT-BR
dump's: A0 with the XA disc type, A1, A2, a point per track; `INDEX 0` and `1`). In
`c:\images\pue1\pue1.{ccd,img,sub}` (the BIN/CUE beside them), mounted with
`vcdmount.exe /d=0 c:\images\pue1\pue1.ccd` from the desktop (the Run box: from SSH it did
nothing). `D:` is then the Swedish disc, and `mcicd.exe` lists its 7 tracks with the
lengths the image gives: data 25:54:05, audio 05:04:14, 04:57:48, 04:49:12, 05:10:45,
04:27:26 and 05:22:74 (the last one frame short, as XP always reports). Mount the PT-BR
image again for PT-BR runs that play the music live; replays do not need it (MCI recorded).
PUE2's image (`PUE2.cue`, the English/Swedish release) has one BIN per track, each audio
track's 2 s pregap stored in its own file (`INDEX 00`); `tools/cue2ccd.py <PUE2.cue> <out>
pue2` takes it since 10.5.2 (the files one after the other: 297,693 sectors, 6 tracks).
**PUE2 (10.5.3, VM1 and VM2 since 2026-12-09)**: that image in `c:\images\pue2\pue2.{ccd,img,sub}`,
mounted the same way (`vcdmount.exe /d=0 c:\images\pue2\pue2.ccd` from the Run box): `D:` is
volume `PUE2`, and `mcicd.exe` lists 6 tracks, data 41:30:23 and audio 05:06:14, 04:59:48,
04:51:12, 05:12:45, 04:29:25.

Track list as MCI reports it (`mcicd.exe`), PT-BR:

| Track | Type | Length |
|---|---|---|
| 1 | data | 20:01:68 |
| 2 | audio | 05:06:14 |
| 3 | audio | 04:59:48 |
| 4 | audio | 04:51:12 |
| 5 | audio | 05:12:45 |
| 6 | audio | 04:29:26 |
| 7 | audio | 05:22:61 |

(mm:ss:frames, 75 frames/s. Track 2 = 5:06, matching our rip in `audio/`. XP's MCI
reports the last track one frame shorter than the image's lead-out gives:
[cd-music.md](../game/cd-music.md#the-track-files-toolscdtrackspy-65-2026-12-03).)

The mixer (`cdcurve list`, 2026-12-03): "Creative Sound Blaster PCI", playback line
"CD Audio" 0x70000 with "CD Volume" 0x12 (what the game finds), a "Wave In" selector with
CD Audio, Line In, Mic (selected), Video, Aux, Phone and **Stereo Mix**. Stereo Mix does
**not** capture the card's output in VMware (a recording of the CD music correlates about 0
with the track): the VM cannot record what it plays. The CD Volume is a system-wide
setting the game changes (its music volume) and reads back at quit; it was 58,980 (0.9)
after the 6.3–6.7 replays.

## Snapshots

Taken by hand in VMware, in order:

| Snapshot | State |
|---|---|
| (several) | XP install, VMware Tools, Legacy Update rounds |
| updated, pre-tools | all updates, static IP |
| display tuned, pre-tools | 1024×768, Classic theme |
| ssh + timer1ms, pre-audio-driver | Bitvise installed, `timer1ms` (later removed). The VM was rolled back here before the tools install. |
| tools baseline | all tools above, no game files. Clean XP base for other RE projects too. |
| game installed, never run | after the PT-BR install, before the first launch |
| before PUE1 (10.4.3) | VM1 on 2026-12-07, idle at its desktop, after the 10.4.2 checks (`C:\PickupRec` with the 10.4.2 `DINPUT.dll` and `pxgame.dll`, the earlier ones as `*-pre1042.dll`), before the Swedish image and `C:\PickupRecSv` |
| before PUE1 (10.4.3) | VM2 on 2026-12-07 (taken with `vmrun snapshot` over SSH to the laptop, 2.5 minutes), idle at its desktop, before the Swedish image; then, as on VM1: the CloneCD image in `C:\images\pue1` mounted on D: from the Run box, the setup.lst files copied to `C:\PickupRecSv` (836 files, 228,657,385 bytes), `ref.cfg`, the 10.4.2 batch files in `c:\tools` (the earlier ones `*.bat.pre1042`), pxrec by `XP_PORT=2223 XPDIR=C:\PickupRecSv tools/docker/winbuild.sh <SV disc> pxrec`, and a firewall exception `PickupExpressSv` for `C:\PickupRecSv\PickUp.exe` on VM1 and VM2 (subnet) |
| before PUE2 (10.5.3) | VM1 on 2026-12-09 (`vmrun snapshot` over SSH to the laptop, 2 min 18 s), idle at its desktop, after the 10.5.2 checks, before the English/Swedish image and `C:\PickupRecEn`; then: the CloneCD image in `C:\images\pue2` mounted on D: from the Run box, the setup.lst files copied to `C:\PickupRecEn` (960 files, 253,029,236 bytes; the exclude list `c:\tools\pue2excl.txt`), `ref.cfg`, pxrec by `XPDIR=C:\PickupRecEn tools/docker/winbuild.sh <EN/SV disc> pxrec`, `c:\tools\callers.bat`, ccdiff in `C:\PickupCcEn` (PUE2's Cc.dll as `CcOrig.dll`) and `C:\PickupCcEnPt` (PT-BR's), the original PUE2 on our Cc.dll in `C:\PickupEnOur` (a name as long as `C:\PickupRecEn`), a firewall exception `PickupExpressEn` for `C:\PickupRecEn\Pickup2.exe` (subnet), `c:\tools\snap.bat`, `netrec.bat` and `netrep.bat`, and the 10.5.3 recordings in `C:\PickupRecEn` (the reference ones, `*-take1`/`-take2`, net1-client, net2-client) |
| before PUE2 (10.5.3) | VM2 on 2026-12-09 (`vmrun`, 2 min 21 s), idle at its desktop, the PT-BR image on D:; then as on VM1: the image on D:, `C:\PickupRecEn`, `ref.cfg`, pxrec (`XP_PORT=2223`), the 10.5.2 batch files in `c:\tools` (the earlier ones `*.bat.pre1052`), `callers.bat`, `snap.bat`, `netrec.bat`, `netrep.bat`, the ccdiff folders, the firewall exception `PickupExpressEn`, net1-host and net2-host in `C:\PickupRecEn`, and `thunder-downtown.pxr`, the one PUE2 reference recorded and replayed on VM2 (its takes `-t6`, `-t7`; [replay.md](replay.md)) |

The last one was taken from the Mac, not by hand: VMware Workstation's `vmrun` works from
an SSH session to the Windows 11 laptop (`tools/vm/win.sh`), the VM running:
`& "C:\Program Files\VMware\VMware Workstation\vmrun.exe" -T ws snapshot "<the VM's .vmx>" "<name>"`
(2 min 39 s for VM1 with its memory; `-T ws list` names the running VMs' `.vmx`,
`listSnapshots "<.vmx>" showTree` the tree).

## Gotchas

- The XP `dir /s` export and `reg export` files are cp437 / UTF-16; `reg export`
  can contain invalid UTF-16 sequences (decode with `errors='replace'`).
- Windows Media Player 11's first run asks for a license; XP's `sndrec32` and
  `mplay32` play files without setup.
