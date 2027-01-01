# Speed

| Machine | Picture | At least |
| :--- | :--- | :--- |
| MacBook Pro with M3 Max | 3456 x 2234, everything on | 120 pictures a second |
| The first M1 with 8 GB | 1440p or less, enlarged | 60 pictures a second. Not measured yet |

99 of every 100 pictures have to meet that, not the average. Also: under 2 seconds to the main menu, under 3 to a map, and under
3 GB of memory.

| A picture at 120 a second has 8.3 ms | May take |
| :--- | ---: |
| Graphics chip, all steps | 7.1 ms |
| of it the main step | 2.9 ms |
| of it the sun's shadows, effects | 0.8 ms each |
| Processor, main thread | 4.0 ms |
| of it one step of the rules | 1.5 ms |

| In view at once | At most |
| :--- | ---: |
| Triangles | 3 million |
| Separate draws | 1,500 |
| Lamps in a map | 32 |

The engine meets this in Prop Hunt, on maps of up to 90 metres with twelve people in them. Those numbers are not this game's. Measure
it on the owner's Mac as soon as its first map is finished.

## Measure

```bash
tools/benchmark.sh
```

It times a fixed walk and the game itself, on a real Mac, and keeps the result in `measurements/`. Measure before and after every
change to drawing, on mains power, with nothing else running. Trust a difference only after two runs of each, in turns. GitHub's
Macs cannot say anything about speed.

When it is too slow, `--benchmark` names the step that takes the time. What usually helped in Prop Hunt: fewer see-through things
in front of each other, fewer separate pieces, and smaller pictures on what is never seen closely.
