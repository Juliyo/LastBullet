"""Minimal glTF 2.0 binary reader for the build tools (numpy only)."""
import json
import struct
from pathlib import Path

import numpy as np

COMPONENTS = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}
TYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}


class Glb:
    def __init__(self, path):
        self.path = Path(path)
        data = self.path.read_bytes()
        assert data[:4] == b'glTF', path
        size = struct.unpack_from('<I', data, 12)[0]
        self.json = json.loads(data[20:20+size])
        self.json_end = 20 + size
        self.bin_offset = 20 + size + 8
        self.data = bytearray(data)

    def view(self, index):
        """(byte offset into the file, stride, item size, dtype, count, components) of an accessor."""
        a = self.json['accessors'][index]
        v = self.json['bufferViews'][a['bufferView']]
        dtype = np.dtype(TYPES[a['componentType']])
        comps = COMPONENTS[a['type']]
        item = dtype.itemsize * comps
        offset = self.bin_offset + v.get('byteOffset', 0) + a.get('byteOffset', 0)
        return offset, v.get('byteStride', 0) or item, item, dtype, a['count'], comps

    def read(self, index, normalize=True):
        a = self.json['accessors'][index]
        offset, stride, item, dtype, count, comps = self.view(index)
        raw = np.frombuffer(bytes(self.data), np.uint8, count * stride if stride else count * item, offset)
        raw = raw.reshape(count, stride)[:, :item].copy()
        out = raw.view(dtype).reshape(count, comps)
        if a.get('normalized') and normalize:
            return out.astype(np.float64) / np.iinfo(dtype).max
        return out.astype(np.float64) if dtype != np.float32 or True else out

    def write(self, index, values):
        """Overwrite an accessor in place, keeping its type and layout."""
        a = self.json['accessors'][index]
        offset, stride, item, dtype, count, comps = self.view(index)
        values = np.asarray(values).reshape(count, comps)
        if a.get('normalized'):
            values = np.rint(values * np.iinfo(dtype).max)
        packed = values.astype(dtype)
        for i in range(count):
            start = offset + i * stride
            self.data[start:start+item] = packed[i].tobytes()

    def save(self, path=None):
        Path(path or self.path).write_bytes(bytes(self.data))


def quat_matrix(q):
    x, y, z, w = q
    return np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
                     [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
                     [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])


def node_matrix(n):
    if 'matrix' in n:
        return np.array(n['matrix'], np.float64).reshape(4, 4).T
    m = np.eye(4)
    m[:3, :3] = quat_matrix(n.get('rotation', [0, 0, 0, 1])) * np.array(n.get('scale', [1, 1, 1]))
    m[:3, 3] = n.get('translation', [0, 0, 0])
    return m
