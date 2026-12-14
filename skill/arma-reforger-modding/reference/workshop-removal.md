# Removing a published addon from the Workshop

Everything below was verified on a real account (10 addons removed in one
sitting) and against the binaries and the live site. Removal is **irreversible**
- there is no undo, no trash, and re-publishing creates a new asset with a new
identity only if you still have the source.

## There is exactly one route

| Route | Works? | Why |
| --- | --- | --- |
| `reforger.armaplatform.com` author page | no | the site has no login or author routes (`/login`, `/account`, `/auth`, `/workshop/new` all return 404) and asset pages carry no owner controls |
| Workbench CLI switch | no | the binary's arguments are `-packAddon*`, `-publishAddon*`, `-gproj`, `-addonsDir`, `-wbModule`, `-link`, `-wbSilent`, `-noThrow`, ... nothing for removal |
| `WorkbenchAPI` script call | no | the only exported names are unrelated (`ExportSurfaceMasks`, `SavePixelRawData`); removal exists solely as the `OnRemoveFromWorkshop` menu handler |
| Workbench menu | **yes** | `File > Remove from Workshop`, then the confirm box |

The menu acts on the **currently open project**, matched by the project's GUID
against the published asset. So the requirement is not the source: it is a
project whose `GUID` is the published ID.

## Stub-project trick for source-less removals

A folder containing only `addon.gproj` is a valid project:

```
GameProject {
 ID "RemoveStub_4BA01CCF4DCFF99B"
 GUID "4BA01CCF4DCFF99B"
 TITLE "RemoveStub 4BA01CCF4DCFF99B"
 Dependencies {
  "58D0FB3206B6F859"
 }
 Configurations {
  GameProjectConfig PC {
  }
  GameProjectConfig XBOX_ONE {
  }
  GameProjectConfig XBOX_SERIES {
  }
  GameProjectConfig PS4 {
  }
  GameProjectConfig PS5 {
  }
  GameProjectConfig HEADLESS {
  }
 }
}
```

`58D0FB3206B6F859` is the base game addon (`<game>\addons\data\ArmaReforger.gproj`);
mounting it keeps the project resolvable.

**The `Configurations` block is mandatory.** Without it Workbench logs

```
INIT (E): Can't get base configurations from game project file
ENGINE (E): Cannot load project '...\addon.gproj'!
```

and exits. A stub with `ID`, `GUID`, `TITLE` and `Dependencies` alone looks
correct and still fails.

Launch it directly - no project browser needed:

```
ArmaReforgerWorkbenchSteamDiag.exe -wbModule=ResourceManager -gproj "<stub>\addon.gproj" -addonsDir "<game>\addons"
```

`-wbModule=ResourceManager` opens the module that owns the File menu. Startup is
about 6 s and the window title becomes `Enfusion Workbench - <TITLE>`.

## Preconditions

- **The game must be closed.** While `ArmaReforgerSteam.exe` runs, Workbench
  either hangs before the window appears or the backend call times out.
- **A dedicated server counts too.** `ArmaReforgerServer.exe` holds the same
  Steam identity; leftover test servers caused repeated
  `TYPE:[WorkshopApi/DeleteAsset] ... Timeout`.
- Steam itself stays open - Workbench takes the identity from it.
- The Steam account must be linked to a Bohemia account, otherwise publishing
  and removing both fail with `Game Identity is not linked with Bohemia
  Account!`. Check for a previous successful publish in
  `Documents\My Games\ArmaReforgerWorkbench\logs\logs_*\console.log`.

## What a success looks like

```
WORKSHOP  : Removing project from Workshop...
WORKSHOP  : Addon was successfully removed from the Workshop
```

The confirm dialog reads **"Do you really want to remove this project from
Workshop?"**. Failure modes seen:

| Log line | Meaning |
| --- | --- |
| `TYPE:[WorkshopApi/DeleteAsset] ... Timeout` | backend request timed out; retry the menu item in the same window |
| `not on workshop` / asset not found | the GUID is not published under the signed-in account, or it was already deleted |
| no WORKSHOP lines at all | the menu item never fired (wrong project open, or the click landed on a disabled item) |

Deleting is idempotent: retrying after a timeout is safe and is the normal fix.

## Verifying that it actually worked

`https://reforger.armaplatform.com/workshop/<GUID>` keeps serving **HTTP 200
with the full mod page from cache for minutes** after a successful delete. A
plain GET therefore lies, and so does `https://api.reforgermods.net/v2/mods/<GUID>`,
which lags longer still. This produced a long false trail of "still live"
reports for addons that were already gone.

Only a cache-busted request tells the truth:

```
GET https://reforger.armaplatform.com/workshop/<GUID>?cb=<random>
  200 -> still published
  404 -> deleted
```

The page flips to 404 roughly 10-60 s after the success line. Re-check up to a
few times, never trust an unparameterised URL, and treat the page as ground
truth over both Workbench's message and the API.

## How many windows at once

- One instance costs roughly 0.8-1.5 GB after startup (a 15 GB machine had
  ~5 GB free with one open). Exceed that and Windows kills an instance mid-run.
- Sequential is the safe default: wait for the window to close, open the next.
- Parallel does work **with ~20 s stagger**, but only the first instance
  authenticates immediately. The others commonly report a `DeleteAsset` timeout
  and then "not on workshop"; clicking the menu item again in that window
  completes the delete. Batch verification afterwards showed every parallel
  removal had in fact landed.

## Checklist

1. Close the game and any dedicated server; leave Steam running.
2. `remove-addon.ps1 -Author <name> -List` to get GUIDs; the `status` column is
   the cache-busted truth, the row count is not.
3. `remove-addon.ps1 -Id <GUID>[,<GUID>...]` - it writes stubs, opens Workbench
   per GUID and prints the one instruction you need to follow. Add
   `-PrepareOnly` to stop after writing the stubs.
4. Per window: `File > Remove from Workshop` -> confirm -> close the window.
5. Trust only the cache-busted page check the script prints at the end.
