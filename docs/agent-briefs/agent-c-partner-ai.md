# Agent C: Improved partner AI, its abilities, and inventory size
From the decomp (read-only reference: ~/Developer/outbreak-decomp/repos/Outbreak-decomp, plus docs/research/partner-ai.md and
src/partner_ai*.cpp) rebuild the partners' behaviour so it follows the original code, then add an "Improved" AI with a switch for each ability:
pick up key items (and who keeps them), use healing, share items and ammo, open doors, use weapons, aggression (defensive, balanced,
aggressive), follow distance, obeying commands. Offer them as ModSettings rows (src/mod_settings.h) in a group "Partner AI" under Game
settings; the scenario rules screen will pick them up later. Then inventory size (HANDOFF_TODO 167): the number of item slots for the
player and each partner, using the decomp's character record and the status screen's slot code; the status screen must draw and select
the extra slots; a smaller size must handle items already carried; check saving, loading and that nothing breaks online (host rule).
Both games. Each ability seen working in play (headless run with pictures or a telemetry log: BH_AI_LOG). Items 124, 159, 167.
