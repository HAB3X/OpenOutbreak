# Settings

They are in `settings.txt`, beside your saves. The game makes the file when it is not there. Change it with any text editor; the game reads it when it starts.
Keys and buttons have a file of their own: [CONTROLS.md](CONTROLS.md).

| Name | Values | What it does |
|---|---|---|
| `language` | `english`, `japanese` | English, or the text of your disc |
| `prompts` | `brackets`, `keys`, `round` | How the game shows a key: [Enter], or a small key, square or round |
| `brightness` | `56` to `163` | 128 is as on the disc |
| `music_volume`, `effects_volume`, `voices_volume`, `movies_volume`, `menus_volume` | `0` to `7` | Each kind of sound by itself. Effects: steps, weapons, enemies and the sounds of a room. Voices: speech and cries. Movies: the sound tracks of movies and scenes |
| `sound_output` | `stereo`, `mono` | |
| `surround` | `off`, `5.1`, `7.1` | OPTIONS shows it under Output, when your loudspeakers have it. Each sound comes from where it is in the room. `sound_output` stays `stereo` with it |
| `sound_device` | `default`, or a name | The loudspeakers to play on. While they are not there, the system's own choice plays |
| `voice_chat` | `off`, `push_to_talk` | Voice chat in rooms that a player hosts. Off, your microphone is never opened |
| `microphone` | `default`, or a name | The one to speak into |
| `voice_chat_volume` | `0` to `7` | How loud you hear the others |
| `voice_chat_range` | `near`, `everyone` | `near`: in play a voice comes from where the character stands, and only from your room. `everyone`: always heard, equally loud |
| `vibration` | `on`, `off` | Of a controller |
| `controller_layout` | `a` to `f` | The game's own TYPE A to F |
| `camera` | `original`, `third_person`, `first_person` | Camera in OPTIONS. `original`: the fixed cameras of the disc |
| `camera_field_of_view` | `40` to `80` | Degrees from the bottom of the picture to the top; for the other two cameras, as are the four below |
| `camera_distance`, `camera_height` | `80` to `280`, `120` to `200` | In centimetres, from the character and from the floor; third person only |
| `camera_shoulder` | `right`, `left`, `middle` | Third person only |
| `camera_crosshair` | `off`, `cross`, `dot` | |
| `skip_intro` | `off`, `on` | No logos before the title |
| `door_speed` | `original`, `fast`, `instant` | How long a way through a door takes. `fast`: a third of the time. `instant`: the next room at once. Everything on the way still happens, and the clock counts it. Not online |
| `fast_forward` | `off`, `2x`, `4x` | How fast the time of play passes while its key, G, is held. The sound keeps its speed. Not online |
| `partner_ai` | `original`, `smart` | The partners that the computer plays. `original`: as on the disc. `smart`: they keep up with you, stay out of doorways and out of your line of fire. They fight what is on you first, keep away from what they cannot fight, and spare their heavy guns. They fetch and share what the group can use, leave keys to you, heal in time and help you up. Not online |
| `show_virus`, `show_health`, `show_weapon` | `off`, `on` | Always in view in play: the virus gauge, the health card, the weapon with its rounds |
| `show_allies` | `by_number`, `off`, `when_needed`, `on` | How each of the others is, and how far the virus has got in them. `when_needed`: only who is hurt, worse, held, poisoned or down, or whose virus passed a tenth, for four seconds. `by_number`: when needed with more than three partners, else off. The key C shows it while held |
| `you_place`, `allies_place`, `fps_place` | such as `bottom_right 16 16 80` | Where your own block and that of the allies stand: a corner, or `top_middle` or `bottom_middle`, how far from its two edges, and the size, 60 to 130. ON SCREEN, Arrange... fills them in |
| `enemy_health`, `damage_numbers` | `off`, `on` | A bar over each enemy; how much each hit took |
| `subtitle_size` | `normal`, `large`, `extra_large` | Of scenes and of what the characters say |
| `subtitle_background` | `off`, `on` | A dark box behind them |
| `auto_aim` | `off`, `on` | With the weapon up you turn to the nearest enemy in sight. Aim again within a second and it is the next one |
| `quick_shot` | `off`, `on` | The key for attacking raises the weapon by itself and fires as soon as it is up |
| `partner_talk` | `normal`, `less`, `off` | `less`: partners no longer talk among themselves. `off`: they only answer you and say what the scenario needs. Not online |
| `fps_counter` | `off`, `on`, `graph` | Pictures a second; `graph` also shows how long each of the last ones took. It stands where Arrange... has it |
| `unlock_everything` | `off`, `on` | Every character, costume, scenario, mode and entry of COLLECTION is open, with the special characters that the game never gives. Your saved game stays as it is, and what you earn meanwhile counts as usual. Offline; not in Original Mode |
| `original_mode` | `off`, `on` | Everything as on the disc, as `--original` does for one start. The disc's OPTIONS then has a row that switches it off |
| `older_graphics` | `off`, `on` | For tests, on Windows and Linux: draws on a new graphics card as on an old one. The picture is the same. It is not in the file until you write it there |
| `servers` | `NAME=ADDRESS;NAME=ADDRESS`, `none` | The servers under JOIN, SERVERS. The address can be a DNS number. `@` and 64 letters behind it are the fingerprint of the key that you trust there. That page fills it in |
| `custom_rules`, `rule_sets` | numbers, `none` | The rules last chosen under DIFFICULTY, Custom, and the sets that have a name. That page fills them in |
| `player_name` | 1 to 19 letters | What other players call you. NETWORK PLAY, Name changes it too |
| `window` | `windowed`, `borderless`, `fullscreen` | How the window lies on the screen. F11 changes it too |
| `look` | `clean`, `original`, `modern` | The whole picture at once. `clean`: sharp and smooth; the game starts with it. `original`: as on the PS2, only larger. `modern`: clean, with the two kinds of light below; slower. It sets the ten below |
| `resolution` | `native`, or a size such as `1920x1080` | How finely the rooms are drawn, and how large the window is. `native`: as fine as your screen, in a window of any size. From `320x200` to `7680x4320`. Letters and menus are always as fine as your screen |
| `textures` | `original`, `sharp` | `sharp` calms floors and walls that sparkle |
| `edges` | `off`, `smaa`, `msaa2`, `msaa4`, `msaa8` | Smooth edges. `smaa` is the lightest, `msaa8` the finest. Not every graphics card has `msaa8`, an Apple M4 for one; then the game takes `msaa4` |
| `shadows` | `original`, `sharp`, `soft` | The shadows of characters |
| `shape` | `4:3`, `16:9`, `16:10`, `21:9`, `window` | Aspect Ratio in OPTIONS. A wider picture shows more at the sides. `window`: as wide as your window or screen, called Auto in OPTIONS |
| `films` | `fill`, `original` | In a picture wider than 4:3, `fill` enlarges the films that have black above and below. Nothing of them is cut away or stretched |
| `frame_rate` | `30`, `60`, `120`, `screen`, `free` | Pictures a second. The game itself runs at its own speed with each. Never more than your screen shows. `screen` and `free`: all that it shows. `30`: as on the PS2. When the graphics card is too slow, there are fewer pictures, evenly |
| `vsync` | `off`, `on`, `adaptive` | `on`: no torn pictures. `off`: a little sooner, but they may be torn. `adaptive`: torn only when one is late |
| `lighting` | `original`, `enhanced` | `enhanced`: rounder light on people and things, from every lamp near them |
| `dynamic_lights` | `off`, `low`, `high` | Shots and flames light the room round them. `high`: with shadows |
| `color_filter` | `off`, `red-green-1`, `red-green-2`, `blue-yellow` | Helps eyes that tell colours apart badly: weak in red, in green, in blue. The health display gets colours of its own with it |
| `color_filter_strength` | `0` to `100` | |
| `less_flashing` | `off`, `on` | Shots, lightning and white screens are softened. Light that stays is as bright as ever after a moment |
| `interface_size` | `100` to `130` | Messages, questions, speech and our own menus, in percent |
| `high_contrast` | `off`, `edge`, `box` | A black edge or a dark box behind letters |
| `contrast`, `gamma` | `50` to `150` | In percent of the game's own |
| `saturation` | `0` to `200` | The same. 0: grey |
| `sharpening` | `0` to `100` | |
| `television` | `off`, `lines`, `curved` | An old television: its lines, and with `curved` its round screen |

- The six from `brightness` to `controller_layout` are in your saved game too. What stands here goes before it; a line that is not here takes the save's once.
- Capitals do not matter.
- A line is a name, `=` and a value: `look = original`. What stands after `#` is a remark.
- The last line counts when two set the same thing. So put `look` first and any of the ten after it.
- A wrong line stays in the file, with what is wrong above it after `#!`. The game starts all the same.
- For one start only: `--setting look original`. `--language japanese` and `--prompts keys` are short for the same.
- `--original` shows the disc's own text and picture, whatever is set.

More about the picture, and what each setting costs: [PICTURE.md](PICTURE.md).
