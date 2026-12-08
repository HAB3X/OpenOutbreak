# Mouse pass: notes from the decomp agent

The decomp agent is not the mouse agent. It read src/pointer.cpp after a coordinator message and made one code fix (see
docs/research/mouse-click-order-decomp2.md). No screen has been tested in a game window by this agent, so the audit table has no tested rows.

Left to do (the mouse agent, or whoever takes the group):
- Test every screen listed in docs/research/mouse-click-order-decomp2.md in both games (tools/ai_scenario.py, --click, --key, --snapshots).
- Check that `SettleBlanks` (6) in src/pointer.cpp does not make fast repeated clicks feel slow; lower it if the game takes the press sooner.
- Keyboard-only and wheel and drag and right-click checks per screen; the cursor hidden in play and shown over menus.
