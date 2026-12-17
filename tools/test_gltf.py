"""CPU import and optional Vulkan screenshot checks for the generated glTF fixture."""
import argparse
import base64
import copy
import json
import os
from pathlib import Path
import struct
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("exe", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--gpu", action="store_true")
args = parser.parse_args()
exe, dest = args.exe.resolve(), args.output.resolve()
dest.mkdir(parents=True, exist_ok=True)
assets = Path(__file__).resolve().parents[1]/"assets/gltf"
source = json.loads((assets/"TestScene.gltf").read_text())
uri, encoded = source["buffers"][0]["uri"].split(",")
data = base64.b64decode(encoded)


def run(name, *options, failure=False, capture=False):
    folder = dest/name
    folder.mkdir(exist_ok=True)
    env = dict(os.environ)
    if capture:
        views = {"solid": [1, 5], "transparent": [0, 5], "front": [1], "back": [1],
                 "reference": range(16), "factors": [0, 1, 2, 10, 11, 12]}
        for sampler in ("repeat", "mirror", "clamp", "linear"):
            views[sampler] = [15]
        env.update(VK_INSTANCE_LAYERS="VK_LAYER_LUNARG_screenshot",
                   VK_SCREENSHOT_FRAMES=",".join(str(10*v+5) for v in views.get(name, [0])))
    p = subprocess.run([exe, *options], cwd=folder, env=env, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, timeout=90)
    (folder/"run.log").write_bytes(p.stdout)
    text = p.stdout.decode(errors="replace")
    assert p.returncode == int(failure) and "VUID-" not in text, (name, p.returncode, text[-500:])
    if failure:
        assert "Fatal error:" in text or "Use --" in text, text
    print(name, "OK", flush=True)
    return text


def save(name, obj, binary=None):
    if binary is not None:
        obj["buffers"][0] = dict(byteLength=len(binary), uri=uri+","+base64.b64encode(binary).decode())
    path = dest/(name+".gltf")
    path.write_text(json.dumps(obj))
    return path


expected = run("binary", "--gltf-check", assets/"TestScene.glb")
assert expected == run("json", "--gltf-check", assets/"TestScene.gltf")
assert "generated=6/1" in expected and expected.count("mesh=0 primitives=6 indices=36") == 2
assert "determinant=-0.8" in expected and "origin=-0.2," in expected
obj = copy.deepcopy(source)
i = len(obj["bufferViews"])
obj["bufferViews"].extend([dict(buffer=0, byteOffset=len(data), byteLength=1),
                           dict(buffer=0, byteOffset=len(data)+4, byteLength=12)])
obj["accessors"][1]["sparse"] = dict(count=1, indices=dict(bufferView=i, componentType=5121),
                                    values=dict(bufferView=i+1))
sparse = save("sparse", obj, data+struct.pack("<I3f", 0, -.8, .1, 0))
run("sparse", "--gltf-check", sparse)
bad = bytearray(data)
bad[source["bufferViews"][source["accessors"][0]["bufferView"]]["byteOffset"]] = 99
invalid = save("bad index", copy.deepcopy(source), bad)
run("index", "--gltf-check", invalid, failure=True)
obj = copy.deepcopy(source)
obj["bufferViews"][0]["byteLength"] = 999999
run("bounds", "--gltf-check", save("bounds", obj), failure=True)
broken = dest/"truncated.glb"
broken.write_bytes((assets/"TestScene.glb").read_bytes()[:33])
run("truncated", "--gltf-check", broken, failure=True)
run("missing", "--scene", failure=True)
run("conflict", "--scene", assets/"TestScene.glb", "--demo", failure=True)

if not args.gpu:
    raise SystemExit()
from PIL import Image

run("lost", "--scene", dest/"not-here.gltf", "--smoke-test", failure=True)
run("load-error", "--scene", invalid, "--smoke-test", failure=True)
run("space", "--scene", save("file with spaces", source), "--smoke-test")


def sample(name, obj, binary=None):
    folder = dest/name
    for n in range(5, 160, 10):
        assert not (folder/f"{n}.ppm").exists(), "Choose a new output directory"
    run(name, "--material-test", save(name, obj, binary), capture=True)
    def pixel(view, x=.29, y=.40):
        with Image.open(folder/f"{10*view+5}.ppm") as im:
            return im.getpixel((int(im.width*x), int(im.height*y)))
    return pixel


def check(rgb, expected, tolerance=3):
    print(rgb, expected, flush=True)
    assert all(abs(a-b)<=tolerance for a,b in zip(rgb,expected))


def gray(linear):
    return (round((1.055*linear**(1/2.4)-.055)*255),)*3


p = sample("reference", copy.deepcopy(source))
check(p(1), (128,128,128))
check(p(10), gray(192/255))
check(p(11), gray(128/255))
check(p(12), gray(64/255))
check(p(13), (66,0,0))
check(p(9), (231,188,244))
check(p(1,.29,.57), (255,255,255))
check(p(13,.29,.57), (124,39,0))
check(p(10,.29,.57), (0,0,0))
check(p(11,.29,.57), (255,255,255))
check(p(12,.29,.57), (255,255,255))
obj = copy.deepcopy(source)
m = obj["materials"][0]
m["normalTexture"]["scale"] = 0
m["occlusionTexture"]["strength"] = 0
m["pbrMetallicRoughness"].update(baseColorFactor=[.5,.5,.5,1], metallicFactor=.5, roughnessFactor=.5)
q = sample("factors", obj)
check(q(1), (92,92,92))
check(q(2), (188,0,188))
assert p(2) != q(2)
check(q(10), gray(96/255))
check(q(11), gray(64/255))
check(q(12), (255,255,255))
assert p(0) != q(0)
print("Material probes passed")
# Sample outside [0,1] using the checker's alpha. Alpha view of an opaque
# material preserves coverage, including texels that MASK would discard.
from PIL import ImageChops


def frame(name, view):
    with Image.open(dest/name/f"{view*10+5}.ppm") as im:
        return im.copy()


def different(a, b, view):
    assert ImageChops.difference(frame(a, view), frame(b, view)).getbbox(), (a, b, view)


def identical(a, b, view):
    assert not ImageChops.difference(frame(a, view), frame(b, view)).getbbox(), (a, b, view)


coords = bytearray(data)
offset = source["bufferViews"][source["accessors"][2]["bufferView"]]["byteOffset"]
for j in range(4):
    u, v = struct.unpack_from("<ff", data, offset+24*j+12)
    struct.pack_into("<ff", coords, offset+24*j+12, 2*u+.23, v)
for name, wrap, filtering in [("repeat",10497,9728), ("mirror",33648,9728),
                               ("clamp",33071,9728), ("linear",10497,9729)]:
    obj = copy.deepcopy(source)
    obj["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"]["index"] = 3
    obj["samplers"][0].update(wrapS=wrap, minFilter=filtering, magFilter=filtering)
    sample(name, obj, coords)
for name in ("mirror", "clamp", "linear"):
    different("repeat", name, 15)
different("mirror", "clamp", 15)
obj = copy.deepcopy(source)
obj["materials"][1]["alphaCutoff"] = 0
sample("solid", obj)
different("reference", "solid", 1)
different("reference", "solid", 5)
obj = copy.deepcopy(source)
for i in (2, 4):
    obj["materials"][i]["pbrMetallicRoughness"]["baseColorFactor"][3] = 0
sample("transparent", obj)
identical("reference", "transparent", 5)
different("reference", "transparent", 0)
# Reversing submission order must not reverse the compositing order.
obj = copy.deepcopy(source)
obj["meshes"][0]["primitives"].reverse()
sample("reversed", obj)
identical("reference", "reversed", 0)
for name, field, value in [("metal", "metallicFactor", 0), ("rough", "roughnessFactor", .1),
                            ("base", "baseColorFactor", [.5,.5,.5,1])]:
    obj = copy.deepcopy(source)
    obj["materials"][0]["pbrMetallicRoughness"][field] = value
    sample(name, obj)
    different("reference", name, 0)
for name, field in [("normalTexture", "scale"), ("occlusionTexture", "strength")]:
    obj = copy.deepcopy(source)
    obj["materials"][0][name][field] = 0
    sample(name, obj)
    different("reference", name, 0)
obj = copy.deepcopy(source)
obj["materials"][0]["emissiveFactor"] = [0,0,0]
sample("emission", obj)
different("reference","emission",0)
print("Sampler, alpha and isolated factor checks passed")

# Keep the camera fixed and turn the pair around its vertical axis. Both quads
# cover the centre. Cyan dominates from the front, red from behind.
pair = copy.deepcopy(source)
parts = pair["meshes"][0]["primitives"]
pair["meshes"][0]["primitives"] = [parts[2], parts[4]]
pair["materials"][4]["doubleSided"] = True
pair["nodes"] = [dict(mesh=0)]
front = sample("front", pair)(1, .5, .5)
pair["nodes"][0]["rotation"] = [0, 1, 0, 0]
back = sample("back", pair)(1, .5, .5)
print("Transparent overlap", front, back)
assert front[1] > front[0] and back[0] > back[1]
