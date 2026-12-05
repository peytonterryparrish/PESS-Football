"""Rebuild the Team screen stadium backdrop end to end (about a minute):

    python Tools/coupe/stadium_build.py [render_dir]

1. stadium_camera.py  -> GameData/UI/Squad3D/camera.json
2. stadium_blender.py -> render_dir/clay.png, id.png, flood.png, beams_0/1/2.png, scene.json (Blender, headless,
                         our own procedural bowl, its floodlights and their shafts in the haze)
3. stadium_paint.py   -> GameData/UI/Squad3D/stadium_base.png, stadium_tint.png, stadium_flag_rect.json, and v0.16's
                         stadium_crowd.png (the fans the game moves), stadium_light.png (the floodlit grade),
                         stadium_beams.png (the shafts, a bank a channel)
                         + ArtWork/coupe/squad3d_v015/stadium_<nation>.png and _lit_1080.png previews
4. stadium_verify.py  -> checks camera.json against the render, ArtWork/coupe/squad3d_v015/verify_*.png
"""
import os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
BLENDER = os.environ.get('BLENDER', r'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe')


def run(cmd):
    print('>', ' '.join(cmd)); subprocess.run(cmd, check=True)


if __name__ == '__main__':
    rd = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else tempfile.mkdtemp(prefix='stadium_')
    run([sys.executable, os.path.join(HERE, 'stadium_camera.py')])
    run([BLENDER, '-b', '--factory-startup', '-P', os.path.join(HERE, 'stadium_blender.py'), '--', rd])
    run([sys.executable, os.path.join(HERE, 'stadium_paint.py'), rd])
    run([sys.executable, os.path.join(HERE, 'stadium_verify.py'), rd])
