wasteland_finale - generator sovjetske baze
===========================================
build_map.py cita originalni wasteland_finale.BMF (backup u sdk_content/backup_drugi_agent_2026-12-18/original_bmf),
preteksturira greybox originalnim Punt materijalima, dodaje sovjetsku bazu (kolibe, karaula, zgrada od cigle,
zatrpani autobusi, stubovi sa zicama, drvece), 3D skybox (planine, panelne zgrade, selo, dimnjak tvornice)
i entitete zavrsne scene (agent_entities.txt, bez crtanih modela).

Gradnja:
  python build_map.py wasteland_finale.vmf      (putanje do BMF-a i agent_entities.txt su na vrhu skripte)
  bin/vbsp.exe -game punt -punt wasteland_finale.vmf      (-punt => BSP v33)
  bin/vvis.exe -game punt wasteland_finale
  bin/vrad.exe -game punt -both -StaticPropLighting -StaticPropPolys wasteland_finale
