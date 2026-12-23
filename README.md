# GX-EXT for Lineage II C4

**Interlude 746 and Classic 110 in the same world** · Maintained by Guytis

GX-EXT extends a Windows L2OFF C4 installation. Two players can use different client protocols, select the same server and meet in the same world. The world process selects a packet format for each connection. Both players share the same C4 characters, NPCs, combat rules, inventory and economy.

[Build](#build-on-windows) · [Configure both protocols](#run-both-protocols) · [Features](#feature-guide) · [Player commands](#player-commands) · [Test a server](#two-client-test) · [Troubleshooting](#troubleshooting)

## What you get

This repository contains the extender source, Visual Studio projects, assembly files, resources, libraries and local build tools. Choose the projects that match the services in your installation.

| Host | Project | Release output | Responsibility |
| --- | --- | --- | --- |
| L2Server | [L2Ext](L2Ext/L2Ext.vcproj) · x64 | `build/world/bin/IlExt.dll` | World logic, packet conversion, gameplay systems and administration |
| L2NPC | [NpcExt](NpcExt/NpcExt.vcproj) · x64 | `build/L2NPC/bin/NpcExt.dll` | NPC scripting, event timers, spawn handling and lottery extensions |
| CacheD | [CachedExt](CachedExt/CachedExt/CachedExt.vcproj) · Win32 | `build/CacheD/bin/CachedExt.dll` | Character and item persistence, custom database requests, admin operations and ban records |
| L2Comm | [L2CommExt](L2Comm/L2CommExt/L2CommExt.vcproj) · Win32 | `build/L2Comm/bin/L2CommExt.dll` | Community board connections and database integration |
| L2LogD | [LogDExt](LogD/LogDExt/LogDExt.vcproj) · Win32 | `build/L2LogD/bin/LogDExt.dll` | Log service connections and database selection |

**Bring your own compatible installation.** You need matching host executables, a login service, database schemas and stored procedures, game scripts, NPC data, HTML, geodata and client installations. The source tree does not include a ready-to-run server, database backups, the full runtime INI set or game clients. Some project entries refer to these external files.

The native extensions depend on specific host layouts and addresses. Check your executable builds in an isolated test installation before loading a DLL. A matching network protocol alone cannot establish binary compatibility.

## Build on Windows

Use Visual Studio 2005 (VC8) with the Win32 and x64 C++ tools, `vcbuild.exe`, the platform SDK and the x64 assembler (`ml64.exe`). The original solution is [InterludeExtension.sln](InterludeExtension.sln). The assembly rules are in [masm64.rules](masm64.rules). The command files use `VS80COMNTOOLS` or the default Visual Studio 8 installation path.

Open PowerShell in the repository root and run the following commands.

```powershell
.\tools\Initialize-Local.ps1
.\tools\Build-World.cmd
.\tools\Build-Services.cmd
```

1. [Initialize-Local](tools/Initialize-Local.ps1) creates `L2Ext/GXSecurityILKey.local.h` with a random 32-byte key on first use. It preserves an existing header. Keep this file private and back it up separately. A paired GXSecurityIL component must use matching private configuration. A fresh key cannot authenticate an existing deployment by itself.
2. [Build-World](tools/Build-World.cmd) builds the x64 world extension. Start here when working on packet formats or gameplay.
3. [Build-Services](tools/Build-Services.cmd) builds the four companion projects. You can skip this step for a world-only build.

The scripts write to `build/` and leave running services alone. Preserve the original source encodings when editing legacy files. The repository's [.gitattributes](.gitattributes) keeps Git from rewriting the native source tree.

## Run both protocols

Merge these sections into the world's existing `IlExt.ini`. Keep the other settings required by your installation.

```ini
[Features]
ProtocolVersion=746

[MultiProtocol]
Enabled=1
Trace=0

[CliExt]
Enabled=0

[ClientUpdater]
Enabled=0
```

Keep `746` as the base revision. `MultiProtocol` adds the per-connection Classic translator. A value of `0` for `MultiProtocol.Enabled` selects the base path alone. Restart the world after changing these settings. Look for `VER[746+110]` in the server status panel when both revisions are active.

The local test setup uses direct connections. Both clients use the same login service and the same game port. CliExt and a tunnel are optional. GXSecurityIL has a separate configuration in `GXSecurityIL.ini`. Configure it independently when using paired components.

| Local test setting | Value |
| --- | --- |
| Login address for clients on the server PC | `127.0.0.1` |
| Client login port | `2106` |
| World connection to the login service | `2104` |
| Shared game port | `7777` |
| World ID | `1` |

Use loopback only when testing on the same machine. The address advertised by the login service must be reachable from the client. For an account-name login on the tested EP30 Global Classic build, check `UseEMailAccount=false` if the client expects an email address.

### What changes on the wire

[MultiProtocol.cpp](L2Ext/MultiProtocol.cpp) chooses the session path. [Protocol110.h](L2Ext/Protocol110.h) and [Protocol110Tables.h](L2Ext/Protocol110Tables.h) define the translation rules. [PacketHandler.cpp](L2Ext/PacketHandler.cpp) connects requests to the world.

| Area | What the Classic adapter handles | Code |
| --- | --- | --- |
| Login and characters | Character selection, name checks, creation requests and return to the lobby | [Requests](L2Ext/ClassicRequests.h), [extended requests](L2Ext/ClassicExRequests.h) |
| World state | Player and NPC information, equipment, targeting, movement, heading, stops and teleport completion | [Layouts](L2Ext/ClassicLayouts.h), [world](L2Ext/ClassicWorld.h), [formats](L2Ext/ClassicFormats.h) |
| Inventory and trade | Item lists, shops, private trade, warehouses, multisell, manor and workshop messages | [Economy](L2Ext/ClassicEconomy.h), [workshop](L2Ext/ClassicWorkshop.h) |
| Skills and interface | Skill information, learning requirements, quests, shortcuts, pets and inspection windows | [UI](L2Ext/ClassicUI.h), [inspection](L2Ext/ClassicInspection.h), [extras](L2Ext/ClassicExtras.h) |
| Social features | Party and clan invitations, clan panels, friends, chat and announcements | [Social](L2Ext/ClassicSocial.h), [clans](L2Ext/ClassicPledge.h), [notices](L2Ext/ClassicNotice.h) |
| Personal settings | Classic key bindings stored separately for each account and character in `Classic110Keys/` | [Settings](L2Ext/ClassicSettings.h) |

**Compatibility limits.** C4 decides whether an action is legal and what it awards. A Classic panel can open even when the corresponding C4 service is unavailable. Some optional requests return an empty list or an unavailable response. Check [ClassicServices.h](L2Ext/ClassicServices.h) and [ClassicRoutes.h](L2Ext/ClassicRoutes.h) before relying on a client-specific transaction. Test the exact client builds you plan to support.

## Feature guide

These sections describe the modules in the source tree. Availability depends on the host build, configuration, database, scripts and client resources. Start with [PostLoad.cpp](L2Ext/PostLoad.cpp) to see which modules initialize together and [NuevasFunciones.cpp](L2Ext/NuevasFunciones.cpp) for custom options.

### Combat, characters and progression

- **Classes and skills.** Class changes, skill acquisition, automatic learning, skill enchantment, reuse timers, buff slots and skill data reloads. The parser extends the effects and conditions available to scripts. See [ClassManager](L2Ext/ClassManager.cpp), [SkillAcquireDB](L2Ext/SkillAcquireDB.cpp) and [SkillDataParser](L2Ext/SkillDataParser.cpp).
- **Character development.** Subclass stacking, rebirth, achievements, hero and VIP systems, player customization, spirit management, grade and armor restrictions, death penalties and resurrection settings. See [SubStack](L2Ext/SubStack.cpp), [Rebirth](L2Ext/Rebirth.cpp) and [Achievements](L2Ext/Achivments.cpp).
- **Combat rules.** Damage and skill modifiers, magical shield defense, abnormal effects, PvP flags, duel handling, equipment bonuses and protections after spawning. Check [SkillMod](L2Ext/SkillMod.cpp), [DuelSystem](L2Ext/DuelSystem.cpp) and [SpawnProtection](L2Ext/SpawnProtection.cpp).
- **Buffs and convenience.** Saved buff schemes, offline buff sellers, automatic item use, infinite shots, auto-loot, herb handling and experience controls. See [SchemeBuffer](L2Ext/SchemeBuffer.cpp) and [OfflineBuffer](L2Ext/OfflineBuffer.cpp).

### PvP, tournaments and clans

- **Scheduled events.** [TvT](L2Ext/TvT.cpp) manages registration, teams, event rules, scoring and rewards. Its mode names include `LTS`, `DM`, `GMGroup`, `KOREAN`, `LMS`, `CTF`, `CTF2`, `DTB`, `CASTLE` and `FORTRESS`. Use the exact spellings in `TvT.ini`.
- **Team and party play.** [Team Arena](L2Ext/TeamArenaEvent.cpp), [party events](L2Ext/PartyEvents.cpp), [PvP events](L2Ext/PvPEvents.cpp) and [clan tournaments](L2Ext/ClanTournament.cpp) have separate rule sets. Tournament standings use `torneo_puntos.txt` and `ClanTournamentRank.txt` where configured.
- **Competition.** Olympiad management and standings, heroes, championships, daily PvP, kill and death statistics, PvP announcements, PK rankings, clan PvP and reputation rankings. See [Olympiad](L2Ext/OlympiadSystem.cpp), [PvP rankings](L2Ext/PvPRank.cpp) and [clan reputation](L2Ext/ClanReputationRank.cpp).
- **Group objectives.** Clan management, command channels, factions, siege statistics, castle and residence management, war delays and checks for coordinated groups in restricted PvP areas. See [ClanSys](L2Ext/ClanSys.cpp), [SiegeStat](L2Ext/SiegeStat.cpp) and [AntiRejunteAudit](L2Ext/AntiRejunteAudit.cpp).

### Items, shops and appearance

- **Equipment.** Enchantment, enchanted set bonuses, augmentation, shadow items, item reuse, item delivery and cursed weapons. [ItemEnchant](L2Ext/ItemEnchant.cpp), [Augmentation](L2Ext/Augmentation.cpp) and [EnchantedSet](L2Ext/EnchantedSet.cpp) contain the corresponding rules.
- **Visual customization.** [VisualArmor](L2Ext/VisualArmor.cpp) supports outfit previews and appearance selection. [Hair2Slot](L2Ext/Hair2Slot.cpp) handles additional accessory slots. Clients need matching item definitions, models and textures.
- **Commerce.** Private stores, offline shops and restoration, trade management, multisell lists and statistics, auctions, freight, warehouses, recipes, manor and gold bar exchanges. See [OfflineShopRestore](L2Ext/OfflineShopRestore.cpp), [Multisell](L2Ext/Multisell.cpp) and [Auction](L2Ext/Auction.cpp).
- **Rewards and services.** Vote checks and rewards, donation options, augmentation services and VIP benefits. External providers require their own configuration. See [VoteSystem](L2Ext/VoteSystem.cpp), [DonateSystem](L2Ext/DonateSystem.cpp) and [VIPSystem](L2Ext/VIPSystem.cpp).

### World, NPCs and economy

- **Rates and drops.** [Dynamic rates](L2Ext/RatesDinamicos.cpp) cover experience, Adena, Ancient Adena, spoil chance and quantity, item drops and raid rewards. [Happy hours](L2Ext/HappyHours.cpp), [custom raid drops](L2Ext/DropRaidsCustom.cpp) and the [drop viewer](L2Ext/DropViewer.cpp) provide additional controls.
- **NPCs and world cycles.** Champion NPCs, scheduled and database-backed spawns, raid boss status, epic items, mining, day and night, eras and Seven Signs. See [NpcSpawnEvent](L2Ext/NpcSpawnEvent.cpp), [DBNpcMaker](L2Ext/DBNpcMaker.cpp) and [RaidBossStatus](L2Ext/RaidBossStatus.cpp).
- **Travel and map rules.** Configurable teleport destinations and schedules, territory checks, door data, collision, lure protection and geodata height lookups. [Geo](L2Ext/Geo.cpp) retains the supplied height if geodata is temporarily unavailable and records a diagnostic once. See also [TeleportBypass](L2Ext/TeleportBypass.cpp) and [DoorData](L2Ext/DoorData.cpp).

### Community and operations

- **Communication.** Chat channels and filters, automatic announcements, HTML caching, party matching, weddings and player support. See [ChatManager](L2Ext/ChatManager.cpp), [Wedding](L2Ext/Wedding.cpp) and [HTMLCacheManager](L2Ext/HTMLCacheManager.cpp).
- **Access controls.** PINs, character locks, jail, CAPTCHA, anti-bot checks, IP and connection limits, firewall rules and optional GXSecurityIL integration. See [CharacterLock](L2Ext/CharacterLock.cpp), [SocketLimiter](L2Ext/SocketLimiter.cpp) and [GXSecurityILServer](L2Ext/GXSecurityILServer.cpp).
- **Operations.** Builder commands, console menus, data reloads, logging, asynchronous file I/O, administration requests, optional client updates and external PvP reporting. See [MenuExtension](L2Ext/MenuExtension.cpp), [BuildCmdHandler](L2Ext/BuildCmdHandler.cpp) and [ClientUpdater](L2Ext/GX_ClientUpdaterServer.cpp). Restrict administration endpoints to trusted operators and set private credentials before use.

## Player commands

These are the command names registered in [UserExCommand.cpp](L2Ext/UserExCommand.cpp). Individual handlers check feature settings, character state and permissions.

| Purpose | Commands |
| --- | --- |
| Help and session | `.help` `.menu` `.ping` `.online` `.restart` `.nosleep` |
| Progression and loot | `.exp` `.autoloot` `.rune` `.timeleft` `.rebirth` `.achiv` |
| Trading and buffs | `.offline_shop` `.sellbuff` `.goldbar` |
| Appearance | `.varmor` `.dressme` `.nodress` |
| Events and competition | `.jointvt` `.event` `.rank` `.faction` `.hero` `.watch` |
| Social | `.engage` `.divorce` `.gotolove` `.stream` |
| Services | `.vip` `.vote` `.checkvote` `.showvote` `.donate` `.captcha` |

## Runtime configuration map

Use these filenames when looking up settings in the source. Several are supplied by the server operator. Keep the original spellings, including `DinamicRates.ini` and `Achivements.ini`.

| Runtime input | Purpose |
| --- | --- |
| `IlExt.ini` and `Customs.ini` | Protocol, feature switches, class and combat rules, custom services |
| `TvT.ini`, `TeamArenaEvent.ini`, `PvPRankEvent.ini` | Event schedules, teams and ranking rules |
| `DinamicRates.ini`, `NpcSpawnEvent.ini`, `DnN.ini`, `CursedW.ini` | Rate changes, NPC schedules, time cycles and cursed weapons |
| `Achivements.ini`, `Fraction.ini`, `Vote.ini`, `ChatManager.ini` | Achievements, player groups, voting and chat |
| `TeleportData.txt` | Teleport destinations and availability |
| `GXSecurityIL.ini`, `Firewall.ini` | Session checks and connection policies |
| `GX-Arena.ini` | Optional PvP reporting endpoint and server identity |
| [CacheD settings](CachedExt/CachedExt/l2cache.ini) | Database selection for GXSecurityIL persistence |

In CacheD, set `[GXSecurityIL] WorldDatabase` to the correct world database. The example uses `lin2world`. Check that the procedures `lin_GXSecurityIL_ApplyBan` and `lin_GXSecurityIL_LoadBans` exist there if using this integration. See the [CacheD note](CachedExt/CachedExt/README.txt).

The sample updater URL is a placeholder. Set `Url` under `[ClientUpdater]` to an endpoint you control before enabling updates. Keep server keys, provider tokens, machine-specific settings and local databases outside version control.

## Two-client test

1. Start the login service and CacheD. Start the world, confirm the game port is ready and check its connection to the login service. Start the NPC service.
2. Sign in with a 746 client and a 110 client using separate test accounts. Select the same world. Test the reverse connection order as well.
3. Check name availability, create a character, return to selection and enter the world. Verify that each client sees the other character, its equipment and nearby NPCs.
4. Move, turn, stop and teleport. Check position, heading and targeting from both windows. Send a party invitation, exchange chat and inspect a skill.
5. Test an inventory change, a shop purchase and a warehouse operation. Relog and verify persistence. Change a Classic key binding and confirm that the other character's settings stay unchanged.

## Troubleshooting

| Symptom | First check |
| --- | --- |
| Only `VER[746]` appears | Verify the working directory and the loaded `IlExt.ini`, then restart the world with `[MultiProtocol] Enabled=1`. |
| Login works but selection fails | Check the registered world ID, the advertised game address and port, and the link from the world to the login service. |
| CacheD reports an invalid column or missing parameter | Compare the installed `user_data` schema and stored procedure signatures, especially `lin_UpdateUserItem`, with the installed CacheD build. |
| Classic shows `Invalid System Message format` | Check [ClassicNotice.h](L2Ext/ClassicNotice.h). The adapter sends plain text announcements through the Classic announcement channel when required. |
| A client crashes while loading a named mesh | Check the named client package against a known working copy for that build. A missing or truncated package needs a client repair. |
| Packet lines fill the console | Set `Trace=0` under `[MultiProtocol]` and restart the world. Use `Trace=1` only for a short diagnostic session. |

When reporting an issue, include the client revision, the action that triggered it, whether the other revision stayed connected and a short redacted log excerpt. Remove account details, keys and private network information.
