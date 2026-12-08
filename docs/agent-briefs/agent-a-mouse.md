# Agent A: mouse and keyboard in every menu, both games
Make the mouse and keyboard work across EVERY menu except the settings screens (src/native_settings.cpp is done): wheel scrolls lists,
drag scrolls and moves sliders, click chooses, right-click goes back, hover shows what is under the pointer, cursor hidden in play and
shown over menus. Start from HANDOFF_TODO items 3, 19, 98; src/pointer.cpp (finders), src/menus*.cpp, src/controls.cpp; the runtime calls
ps2_mouse_moved, ps2_take_click, ps2_take_mouse_event, ps2_mouse_left_held. Reach each screen headless with tools/ai_scenario.py
and --click/--key/--snapshots, with a picture before and after. Screens, each in File 1 and File 2: title, single play, scenario and
character select, difficulty, status (items, special, file), map (wheel zoom, drag scroll), item box, shop, collection, character log,
lobby and network screens, file select and save/load, text entry. Write what was tested and fixed in docs/research/mouse-audit.md.
Done: each screen usable by mouse alone and by keyboard alone, seen in pictures, committed in small commits on your branch.
