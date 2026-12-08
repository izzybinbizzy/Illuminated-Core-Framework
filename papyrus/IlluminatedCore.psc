Scriptname IlluminatedCore Hidden
{The script functions of Illuminated Core Framework (Illuminated.dll). Every function is global and native: call it as
IlluminatedCore.CoreVersion() from any script. The same rules as the plugin interface (IlluminatedCoreAPI.h) hold: a mod names
itself once with Register, every call after names the same mod, and a call the core cannot use returns False / 0 and leaves its
reason for LastProblem. Nothing here runs a script every frame: a pulse is played by the game's own light dimmer.

Moments arrive as mod events any script can register for with RegisterForModEvent:
  "IlluminatedCore_Moment"     strArg = the moment's name, numArg = its number (see MomentName), sender = None
  "IlluminatedCore_LightMade"  strArg = the node's name, numArg = the light's number, sender = the reference
The moments are 1 DataLoad, 2 AfterAllPlugins, 3 PreLoadGame, 4 NewGame, 5 PostLoadGame, 6 LightsDropped. A light number is
let go by the core at PreLoadGame and NewGame: a script keeps none across a load. LightsDropped and IlluminatedCore_LightMade
are not sent by this version yet: they come with the light functions (MakeLight returns 0 until then).

Pulse names: none, fire, frost, shock, healing, absorbhealth, absorbmagicka, absorbstamina, poison, illusion, conjuration,
alteration, magelight, ward, rune. Lighting numbers: 0 Community Shaders, 1 ENB, 2 Vanilla.}

; ---------------------------------------------------------------- what is there
; the core's version as one number: major * 1000000 + minor * 1000 + patch (1.0.0 is 1000000); 0 when the core is not loaded
Int Function CoreVersion() Global Native
; the lighting found when the game's data loaded: 0 Community Shaders, 1 ENB, 2 Vanilla
Int Function LightingFound() Global Native
; the same as words: "Community Shaders", "ENB" or "Vanilla"
String Function LightingName() Global Native
; whether a part of the core runs this session ("illuminated", "relight", "creatures", "soulgemhub", "dynamicwards", ...)
Bool Function IsPartAwake(String asPart) Global Native
; a moment's name by its number ("" for none)
String Function MomentName(Int aiMoment) Global Native

; ---------------------------------------------------------------- who is calling
; a mod names itself once per game session (1 to 63 plain letters, no / \ = [ ] ; # and no space at either end) with its author's
; name; the name is the line
; the player sees on the core's Installed page with its own switch. True when the mod may use the core (False: a bad name, a name
; another author's mod already took, or the player switched it off)
Bool Function Register(String asModName, String asAuthor) Global Native
; why the mod's last call was refused, in words ("" when it was not)
String Function LastProblem(String asModName) Global Native

; ---------------------------------------------------------------- a share of a light's brightness
; a factor the mod puts on every light of one part of the core ("" = every part): 0 dark, 1 no say, at most 16. Several mods'
; shares multiply, held to 16 in all
Bool Function SetShare(String asModName, String asPart, Float afShare) Global Native
; the share back to no say (1)
Bool Function ClearShare(String asModName, String asPart) Global Native

; ---------------------------------------------------------------- lights of the mod's own, made by the core
; a point light hung on a node of a loaded reference ("" = the reference's root); color 0-255 each (any other is refused), radius in game units, fade as
; the game's own. Returns the light's number, or 0 when it was refused. The core hangs it again after a cell change and lets it go
; when the reference unloads
Int Function MakeLight(String asModName, ObjectReference akRef, String asNode, Int aiRed, Int aiGreen, Int aiBlue, Float afRadius, Float afFade) Global Native
Bool Function ReleaseLight(String asModName, Int aiLight) Global Native
; a pulse shape by name at a depth of 0 to 2 (0 = steady)
Bool Function SetPulse(String asModName, Int aiLight, String asPulse, Float afDepth) Global Native
; the mod's own loop: matching arrays of seconds and factors - the first at 0, the last at the loop's length with the first
; factor, seconds rising, factors 0 to 16, at most 1024 keys and ten minutes. One bad key refuses the whole loop
Bool Function SetPulseKeys(String asModName, Int aiLight, Float[] afSeconds, Float[] afFactors) Global Native
