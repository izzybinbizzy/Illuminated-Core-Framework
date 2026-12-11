Scriptname IlluminatedCoreExample extends ReferenceAlias
{An example for mod authors: the player's alias on a start-game-enabled quest that names itself to Illuminated Core Framework,
dims every light of the core's spell parts to 80 percent, and hangs a slow ward-shaped glow on the player's left hand while the
quest runs. Fill the alias with the player (Specific Reference: PlayerRef). Copy it, rename the script and the mod's name, and
keep only what the mod needs.}

String Property ModName = "Example Glow" AutoReadOnly
String Property Author = "An Author" AutoReadOnly

Int glow = 0
Bool busy = False
Bool again = False
Bool dropped = False

; the quest starts: once per game
Event OnInit()
	Connect()
EndEvent

; a save has loaded. The light number kept in the save means nothing any more (the core let every light go before the load), and
; SKSE keeps a script's mod-event registrations in its co-save, which may be missing or older than the save: ask for both again
; here, on every load. Only the player's alias (or a script on the player) hears this event
Event OnPlayerLoadGame()
	dropped = True
	Connect()
EndEvent

Function Connect()
	RegisterForModEvent("IlluminatedCore_Moment", "OnCoreMoment")
	Setup()
EndFunction

; the core's moments. After a load the glow is hung again from OnPlayerLoadGame, not from moment 5
Event OnCoreMoment(String asEventName, String asMoment, Float afNumber, Form akSender)
	Int moment = afNumber as Int
	If moment == 3
		; PreLoadGame: the core lets every light go
		dropped = True
	ElseIf moment == 4
		; NewGame: the core lets every light go - a glow OnInit made before this moment reached the script is gone, so it is made again
		dropped = True
		Setup()
	EndIf
EndEvent

; one setup at a time: a script lets other events in while it waits on a call, so two setups could both find no glow and make two
; lights. A setup asked while one runs only marks that the running one goes round once more
Function Setup()
	again = True
	If busy
		Return
	EndIf
	busy = True
	While again
		again = False
		SetupOnce()
	EndWhile
	busy = False
EndFunction

Function SetupOnce()
	; an old Illuminated.dll in the core's place, or no core at all, answers 0
	If SKSE.GetPluginVersion("Illuminated") < 1 || IlluminatedCore.CoreVersion() < 1000000
		Debug.Trace(ModName + ": Illuminated Core Framework is not installed - running without it")
		Return
	EndIf
	If !IlluminatedCore.Register(ModName, Author)
		Debug.Trace(ModName + ": not let in - " + IlluminatedCore.LastProblem(ModName))
		Return
	EndIf
	If dropped
		; the core let its lights go. The number kept may still name a light made after that moment, before the script heard it,
		; so it is let go too; a number the core no longer has is refused and changes nothing
		dropped = False
		If glow != 0
			IlluminatedCore.ReleaseLight(ModName, glow)
			glow = 0
		EndIf
	EndIf
	IlluminatedCore.SetShare(ModName, "", 0.8)
	If glow == 0
		glow = IlluminatedCore.MakeLight(ModName, GetReference(), "NPC L Hand [LHnd]", 120, 170, 255, 160.0, 0.6)
		If glow == 0
			Debug.Trace(ModName + ": no light - " + IlluminatedCore.LastProblem(ModName))
			Return
		EndIf
	EndIf
	IlluminatedCore.SetPulse(ModName, glow, "ward", 0.5)
EndFunction
