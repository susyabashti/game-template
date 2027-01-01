"""Write what the game loads for a map: python art/maps/build.py lantern-yard [--plain]

A map with finished art gets solids that follow what is drawn, see finish/fit.py. That takes one or two minutes for each
map. `--plain` leaves the solids as they are in the layout, for trying one out.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "finish")]
import layout  # noqa: E402
import make  # noqa: E402
import terrain  # noqa: E402

if __name__ == "__main__":
    plain = "--plain" in sys.argv
    for name in [a for a in sys.argv[1:] if a != "--plain"] or ["lantern-yard"]:
        m = make.part_of(name, "plan").build()
        if m.bumps():
            sys.exit(f"{name}: nobody can walk up these stairs: {m.bumps()}")
        gaps = terrain.gaps(m) if m.grounds else []
        if gaps:
            sys.exit(f"{name}: one can get below the ground at {gaps}")
        game = m.game()
        if not plain:
            if make.finished(name):
                import fit
                own = make.part_of(name, "finish")
                top = getattr(own, "OUT_OF_REACH", 1e9)      # Nobody and nothing gets up there, so roofs need no solids.
                game = m.game([s for s in fit.fit(own.build(m)) if s["at"][1] < top])
        out = os.path.join(HERE, "..", "..", "content", "maps", name)
        os.makedirs(out, exist_ok=True)
        layout.write(os.path.join(out, "map.json"), game)
        print(f"{name}: {len(game['solids'])} solids, {len(m.spots)} spots, {len(m.lamps)} lamps, {len(m.zones)} zones")
