import { model, flow } from "./scene.mjs";
import fs from "node:fs";
const write = (f, b) => fs.writeFileSync("out/" + f, b);
fs.mkdirSync("out", { recursive: true });
const bytes = (a) => Buffer.from(a.buffer, a.byteOffset, a.byteLength);
const u32 = (...a) => bytes(new Uint32Array(a));
function exportModel(id) {
  let chunks = [],
    size = 0,
    mesh = [],
    doc = {
      asset: { version: "2.0", generator: "Kilnray Lab" },
      scene: 0,
      scenes: [{ nodes: [0] }],
      nodes: [{ mesh: 0 }],
      meshes: [{ primitives: [] }],
      materials: [],
      bufferViews: [],
      accessors: [],
    };
  function accessor(array, isIndex = false) {
    let data = bytes(array);
    const v =
      doc.bufferViews.push({
        buffer: 0,
        byteOffset: size,
        byteLength: data.length,
        target: isIndex ? 34963 : 34962,
      }) - 1;
    chunks.push(data);
    size += data.length;
    const a = {
      bufferView: v,
      componentType: isIndex
        ? array.BYTES_PER_ELEMENT === 2
          ? 5123
          : 5125
        : 5126,
      count: isIndex ? array.length : array.length / 3,
      type: isIndex ? "SCALAR" : "VEC3",
    };
    if (!isIndex) {
      a.min = [Infinity, Infinity, Infinity];
      a.max = [-Infinity, -Infinity, -Infinity];
      array.forEach((x, i) => {
        a.min[i % 3] = Math.min(x, a.min[i % 3]);
        a.max[i % 3] = Math.max(x, a.max[i % 3]);
      });
    }
    return doc.accessors.push(a) - 1;
  }
  for (const { material: k, P, N, F } of model(id)) {
    const p = new Float32Array(P),
      n = new Float32Array(N),
      f = new Uint32Array(F);
    mesh.push(u32(k, p.length / 3, f.length), bytes(p), bytes(n), bytes(f));
    const mat = {
      name: ["Ruby", "Style", "Crown"][k],
      pbrMetallicRoughness: {
        baseColorFactor: [
          [0.56, 0.003, 0.006, 1],
          [0.38, 0.13, 0.02, 1],
          [0.97, 0.985, 1, 1],
        ][k],
        metallicFactor: 0,
        roughnessFactor: [0.34, 0.4, 0.018][k],
      },
    };
    if (k === 2) {
      doc.extensionsUsed = ["KHR_materials_transmission", "KHR_materials_ior"];
      mat.extensions = {
        KHR_materials_transmission: { transmissionFactor: 1 },
        KHR_materials_ior: { ior: 1.52 },
      };
    }
    doc.meshes[0].primitives.push({
      attributes: { POSITION: accessor(p), NORMAL: accessor(n) },
      indices: accessor(p.length / 3 < 65535 ? new Uint16Array(F) : f, true),
      material: doc.materials.push(mat) - 1,
    });
  }
  doc.buffers = [{ byteLength: size }];
  let json = JSON.stringify(doc);
  json += " ".repeat((4 - (json.length % 4)) % 4);
  write(
    id + ".glb",
    Buffer.concat([
      u32(0x46546c67, 2, 28 + size + json.length, json.length, 0x4e4f534a),
      Buffer.from(json),
      u32(size, 0x004e4942),
      ...chunks,
    ]),
  );
  write(id + ".mesh", Buffer.concat(mesh));
}
exportModel(0);
exportModel(1);
const frames = Number(process.argv[2] || 1),
  count = Number(process.argv[3] || 85000);
for (let id of [2, 3])
  for (let i = 0; i < frames; i++)
    write(
      id + "-" + i + ".pts",
      bytes(flow(id, count, i / Math.max(1, frames - 1))),
    );
