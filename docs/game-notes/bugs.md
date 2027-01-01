# Bugs of the original games

Mistakes that were never corrected after the release, and what `runtime/game_fixes.c` does about them. `--original` turns
all of it off. The game files stay as they are: a script is corrected on its way to the engine, a reward in memory.

## Corrected

| Game | What goes wrong | Cause | Seen in the game |
|---|---|---|---|
| Autumn | Steeplechase Training cannot be ridden | `E1_Quest_L00_024` starts `L00_GeneralRiding_2`, which does not exist, and sets up `L00_Event_Jumping_2b` | the course starts |
| Autumn | Steeplechase: bronze gives no experience, and the training gives that of the gold medal | the points of `E1_Quest_L00_021` to `024` are one row too low | bronze and its level |
| Autumn | Lighthouse Race: the same | `E1_Quest_L00_029` to `032` | points in memory |
| Autumn | Firgrove Cross-Country does not set its number | a slash is missing in `E1_Quest_L09_004` | no missing object any more |
| Spring | Beauvista Dressage: silver, gold and the training are never won | the race reports to `E3_Quest_L03_008` to `010` of the Beach Slalom | silver |
| Spring | Beauvista Race Training gives nothing | `E3_Quest_L06_010` starts the race with the number of the gold medal | the training |
| Spring | Rockville Dressage for silver carries the headline of bronze | `E3_Quest_L01_010` | the headline |
| Summer | Cod Point Reining, Castle Bay Pole Bending and Lone Star Reining give every medal for any number of points above 0 | `E4_Race_05`, `06` and `09_B` have no `ScoreCondition` | 90 of 143 fails, 150 wins |
| Summer | Snake Bite Show Jumping ignores the limit of faults | `E4_Race_03` has no `ErrorCondition` | 12 faults of 8 fail, 4 win |
| Summer | Castle Bay Pole Bending Training trains nothing | the skill of `E4_Quest_L08_011` is empty | the correction is in the log |
| Winter | three sounds are never heard | they have two channels but are made for a place in the world, and DirectSound refuses that. Our mixer plays both from the place | no failure in the log. Which sounds they are is not known |
| Summer | the help of Snake Bite Show Jumping never opens | `E4_Quest_L04_006` opens `Tutorial_WesternPleasure`, the page is called `Tutorial_ShowJump` | the correction is in the log |
| all four | things that a quest gives are lost after saving and loading, and the quest cannot be finished any more | after loading, a message (`loaded_message` in the engine's config, `0x1B1` in `2007-12` and `0x1B0` in the other two) tells every quest's state to its things again. A thing of a finished quest then takes its item out of the bag if a quest has given it (`thing_state` in the engine's config, flag `0x10` at `+0x1FC` of the item), even if another quest gave it. It needs an item that one quest lets you collect and a later one gives | `E4_Quest_L03_002` in Summer: 5 skulls after loading, 0 with `--original`. Which quests of the other games it hits is not known |
| Winter | the story stands still after saving and loading in the castle of the last chapter | `InScotland` is saved, but nothing looks at it after loading. `MrSands_2`, who gives the last quests, stays away, both maps show Jorvik and the day goes on | he stands there and speaks, the maps show the castle |
| Autumn | after saving and loading in Scotland the sun shines, and both maps show Jorvik | the same. The sky, the rain and the grass of Scotland come only with the journey | rain, dark sky, the right maps |
| all four | the game ends with a crash when a quest is handed in | an item can name what it turns into: the empty bucket names the full one, and the full one the empty one. When a quest wants its item back and the bag has none, each asks the other without end (`take_item` in the engine's config, names at `+0x154` and `+0x170`, number at `+0xD8`). It happens after a second bucket was taken while a full one was in the bag | `E2_Quest_L01_008` in Winter: crash before, also with `--original`, handed in now |
| all four | Escape does nothing in the world | the program starts `/Inventory/FadeDownGoToMenu`, and no game has an object at that place. `focus.c` presses the button of the menu in the bar instead | the menu opens |
| all four | a crash when the world is taken down while a quest is being talked about | the window of the talk, and the two that ask about a quest, keep the address of the quest at `+0x3C` and send it a message when they stop, but by then the quest is gone (`quest_windows` and `quest_gone` in the engine's config). It was seen in Summer when a test run loaded a saved game by a click on the hidden menu. A player cannot open the menu during a talk, and closing the window in the middle of one ended without a crash even without the correction | in all four games a saved game is loaded out of a talk |

The races without a limit use that of `E4_Race_XX`, a template which the game carries but never starts.

A quest holds its experience at `+0xE0` in all three engine builds. Its skills lie at `+0xE4` to `+0xF4`; in `2008-11` the
one for scores is at `+0xF4`.

## Not a mistake

- Autumn has six competitions without a course: the four races against Sabine, the marsh cross-country and the Firgrove
  endurance ride. Nobody in the world offers them, and their medals are switched off. They were given up before the release.
- Nobody gives 19 quests of Autumn: `L00_025` to `028`, `L00_045` to `048`, `L01_007`, `L02_012`, `L03_008`, `L05_004` to `006`, `L07_005`, `L09_001`, `L09_002`,
  `L10_002` and `L11_002`. In Spring it is the same with `L07_008`, `L08_011` and `L08_012`.
- After loading far away from the horse, the four small bars at the bottom are full and the yellow one is empty. They are right again as soon as the rider is beside it, and no value is
  lost. It is the same with `--original`, seen in Winter. Players may have meant this when they wrote that the horse is reset after loading.
- In Summer a rider who stands on a slope slides down, and the bar of experience is empty after loading until the next points. Both also with `--original`.
- In Winter it snows inside the riding hall, also with `--original`.
- Castle Pole Bending in Summer is called faulty by players. Its scripts are complete, and the training is won and paid.
- Players report a crash when a dressage reaches exactly 0 points. Here it ends as a lost race, in Spring and in Summer.

## How they were found

In a test run the log names every object that a script looks for in vain: `script: there is no ...`. The rest came from
comparing quests with each other: which race a quest starts, which quest the race reports to, and what the medals of one
competition give.
