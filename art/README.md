# Art

Scripts that make what the game loads. Nothing in `content/` is made by hand, so everything can be changed by a line and made again.

| Folder | Makes | How |
| :--- | :--- | :--- |
| `maps` | Places: what is solid, and what one sees | Skill `new-map` |
| `props` | Objects | Skill `new-prop` |
| `audio` | Sounds and music | Skill `new-sound` |
| `screens/icons` | Small pictures for the interface | Skill `new-screen` |
| `logo` | The app's icon | `python3 art/logo/make.py` |
| `page` | The page on which all of it is looked at and approved | Skill `review-page` |

They need Python 3.13 with `bpy==5.3.1` (Blender without its window), `numpy`, `scipy`, `Pillow` and `resvg_py`, then `ffmpeg`, and `gltfpack` from npm. None of them is needed to build the game.

In a cloud environment for Claude, put these two lines into its setup script:

```bash
pip install bpy==5.3.1 numpy scipy Pillow resvg_py
npm install -g gltfpack
```
