Scriptname IlluminatedCoreExample extends Quest
{An example for mod authors: a start-game-enabled quest that names itself to Illuminated Core Framework, dims every light of the
core's spell parts to 80 percent, and hangs a slow ward-shaped glow on the player's left hand while the quest runs. Copy it,
rename the script and the mod's name, and keep only what the mod needs.}

String Property ModName = "Example Glow" AutoReadOnly
String Property Author = "An Author" AutoReadOnly

Int glow = 0

Event OnInit()
	RegisterForModEvent("IlluminatedCore_Moment", "OnCoreMoment")
	Setup()
EndEvent

; a script's mod-event registrations do not last through a save's load: the player alias or quest asks again from
; OnPlayerLoadGame, and the core's moments then tell what to hang again
Event OnCoreMoment(String asEventName, String asMoment, Float afNumber, Form akSender)
	Int moment = afNumber as Int
	If moment == 3 || moment == 4
		; PreLoadGame / NewGame: the core lets every light go, so the number kept here means nothing any more
		glow = 0
	ElseIf moment == 5
		; PostLoadGame: hang the glow again
		Setup()
	EndIf
EndEvent

Function Setup()
	; an old Illuminated.dll in the core's place, or no core at all, answers 0
	If SKSE.GetPluginVersion("Illuminated") < 1 || IlluminatedCore.CoreVersion() < 1000000
		Debug.Trace(ModName + ": Illuminated Core Framework is not installed - running without it")
		Return
	EndIf
	If !IlluminatedCore.Register(ModName, Author)
		Debug.Trace(ModName + ": not let in - " + IlluminatedCore.LastProblem(ModName))
		Return
	EndIf
	IlluminatedCore.SetShare(ModName, "", 0.8)
	If glow == 0
		glow = IlluminatedCore.MakeLight(ModName, Game.GetPlayer(), "NPC L Hand [LHnd]", 120, 170, 255, 160.0, 0.6)
		If glow == 0
			Debug.Trace(ModName + ": no light - " + IlluminatedCore.LastProblem(ModName))
			Return
		EndIf
	EndIf
	IlluminatedCore.SetPulse(ModName, glow, "ward", 0.5)
EndFunction
