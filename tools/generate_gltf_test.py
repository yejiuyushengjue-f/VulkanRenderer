"""Rebuild the small, original glTF test assets with Python's standard library."""
import base64
import json
from pathlib import Path
import struct
import zlib

directory = Path(__file__).resolve().parents[1] / "assets/gltf"
directory.mkdir(exist_ok=True)
blob = bytearray()
doc = dict(asset={"version": "2.0"}, scene=0, bufferViews=[], accessors=[],
           images=[], textures=[], materials=[], meshes=[], nodes=[], scenes=[{"nodes": [0]}])


def view(data, **extra):
    blob.extend(bytes(-len(blob) % 4))
    doc["bufferViews"].append(dict(buffer=0, byteOffset=len(blob), byteLength=len(data), **extra))
    blob.extend(data)
    return len(doc["bufferViews"]) - 1


def acc(v, count, kind, component=5126, **extra):
    doc["accessors"].append(dict(bufferView=v, count=count, type=kind, componentType=component, **extra))
    return len(doc["accessors"]) - 1


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag+data))


def image(color, cut=False):
    data = bytearray()
    for y in range(8):
        data.append(0)
        for x in range(8):
            data.extend(color)
            data.append(0 if cut and (x//2 + y//2) % 2 else 255)
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", 8, 8, 8, 6, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(data)) + chunk(b"IEND", b""))
    doc["images"].append(dict(bufferView=view(png), mimeType="image/png"))
    doc["textures"].append(dict(source=len(doc["images"])-1, sampler=0))
    return len(doc["textures"]) - 1


doc["samplers"] = [dict(magFilter=9728, minFilter=9728, wrapS=33648, wrapT=33071)]
gray = image([128]*3)
orm = image([64, 128, 192])
normal = image([204, 128, 230])
mask = image([255, 150, 30], True)
doc["materials"] = [
    dict(pbrMetallicRoughness=dict(baseColorTexture=dict(index=gray), metallicRoughnessTexture=dict(index=orm)),
         occlusionTexture=dict(index=orm), normalTexture=dict(index=normal, texCoord=1),
         emissiveTexture=dict(index=gray), emissiveFactor=[0.25, 0, 0]),
    dict(alphaMode="MASK", doubleSided=True, pbrMetallicRoughness=dict(baseColorTexture=dict(index=mask), metallicFactor=0)),
    dict(alphaMode="BLEND", doubleSided=True, pbrMetallicRoughness=dict(baseColorFactor=[0, 1, 1, .5], metallicFactor=0)),
    dict(emissiveFactor=[.2, .02, 0], pbrMetallicRoughness=dict(metallicFactor=0)),
    dict(alphaMode="BLEND", pbrMetallicRoughness=dict(baseColorFactor=[1, .05, .02, .5], metallicFactor=0))]
order = [0, 1, 2, 2, 3, 0]
indices = acc(view(bytes(order)), 6, "SCALAR", 5121)
parts = []
for i, (x, y, z) in enumerate([(-.55, .55, 0), (.55, .55, 0), (.12, -.55, .2),
                               (-.55, -.55, 0), (.5, -.55, .1), (.55, -.55, -.1)]):
    raw = bytearray()
    for j in (order if i == 1 else range(4)):
        u, v = [(0, 1), (1, 1), (1, 0), (0, 0)][j]
        raw.extend(struct.pack("<5f4B", x+u-.5, y+.5-v, z, u, v, 255, 255, 255, 255))
    buf = view(raw, byteStride=24)
    n = len(raw)//24
    pos = acc(buf, n, "VEC3", min=[x-.5, y-.5, z], max=[x+.5, y+.5, z])
    uv = acc(buf, n, "VEC2", byteOffset=12)
    color = acc(buf, n, "VEC4", 5121, byteOffset=20, normalized=True)
    part = dict(attributes=dict(POSITION=pos, TEXCOORD_0=uv, TEXCOORD_1=uv, COLOR_0=color))
    if i != 1:
        part["indices"] = indices
    if i < 5:
        part["material"] = i
    parts.append(part)
doc["meshes"] = [dict(primitives=parts)]
doc["nodes"] = [dict(children=[1, 2], translation=[1, 2, 0]),
                dict(mesh=0, translation=[-1.2, 0, 0]),
                dict(mesh=0, matrix=[-1,0,0,0, 0,.8,0,0, 0,0,1,0, 1.2,0,0,1])]
doc["buffers"] = [dict(byteLength=len(blob))]
header = json.dumps(doc, separators=(",", ":")).encode()
header += b" " * (-len(header) % 4)
blob.extend(bytes(-len(blob) % 4))
glb = (struct.pack("<4sIII4s", b"glTF", 2, 28+len(header)+len(blob), len(header), b"JSON") +
       header + struct.pack("<I4s", len(blob), b"BIN\0") + blob)
(directory / "TestScene.glb").write_bytes(glb)
doc["buffers"][0]["uri"] = "data:application/octet-stream;base64," + base64.b64encode(blob).decode()
(directory / "TestScene.gltf").write_text(json.dumps(doc, indent=2)+"\n", encoding="utf8")
