# 0001: An engine of our own

**Decided** in December 2026 for Prop Hunt, and taken over for every game made from this template.

Our games are small and polished: a few compact places, few players, one clear look. For that, a renderer written for Apple's
chips is faster and starts quicker than a large general engine. And all of it is text in one repository: it builds with one
command, several people can work at once, and it can be run, pictured and measured without anybody clicking in an editor. That last
point is what makes the way we work possible.

| | Ours | Unreal | Unity | Godot |
| :--- | :--- | :--- | :--- | :--- |
| Made for Apple silicon | Yes | Through a layer | Through a layer | Through a layer |
| Works without an editor | Yes | No | Hardly | Mostly |
| Large open worlds | No | Best | Yes | Some |
| Other systems | Each needs its own renderer | Ready | Ready | Ready |
| Costs | None | 5% above $1 million of revenue | Paid plan above $200,000 a year | None |

What we do not write ourselves: [Jolt](https://github.com/jrouwe/JoltPhysics) for what is solid,
[netcode](https://github.com/mas-bandwidth/netcode) for encrypted connections, and stb_vorbis for reading sounds.

**Another engine is the better choice** for a huge open world, for a game that has to be on consoles or phones from the first day, or
for a flat game seen from the side. Say so to the owner before starting such a game from this template.
