# Addresses not yet placed in TU2

On the `tu2` branch every retail address in the repo points into the Title Update 2 image (build 12070) instead of
the disc image (11855). The rows here are the ones that could not be placed with confidence: functions that were
rewritten or removed in TU2, and a few constants that moved. They were taken out of the matching TSVs so no tool
reads a wrong address. In sources, the same cases are marked `// @tu0-address` / `// @tu0-rdata` (the old address,
which the tools ignore).

Each one is settled when its code is moved to TU2.
