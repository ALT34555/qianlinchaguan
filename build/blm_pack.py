"""Write independently compressed building meshes at their original BLM offsets."""

from array import array
import hashlib
from itertools import groupby
from pathlib import Path
import re
import shutil
import struct
import sys
import tarfile
import zlib


HEADER = struct.Struct('<4sII')
POOL_HEADER = struct.Struct('<4s6I')
PAGE_ROW = struct.Struct('<3I')
PAGE_VERTICES = 4096
ROW = struct.Struct('<6I')
REFERENCE_FOOTER = struct.Struct('<4sIII')
REFERENCE_ROW = struct.Struct('<5I')
REFERENCE_MEMBER = struct.Struct('<3I')
REFERENCE_PAGE_BYTES = 32 * 1024
REFERENCE_PAGE_MEMBERS = 32
REFERENCE_MAGIC = {b'BVI1', b'BVI2', b'BCI1'}
UINT32 = struct.Struct('<I')
MAX_ROWS = 65536
MAX_MESH = 32 * 1024 * 1024
MAX_FILE = 512 * 1024 * 1024
INCLUDE = re.compile(r'^#include "([^"]+)"', re.MULTILINE)
MODEL = re.compile(r'^\{\{[^\n]*\},(\d+),(\d+),(\d+)\},?$', re.MULTILINE)
ITEM = re.compile(r'^#define ITEM_ROW_(item_[a-z0-9_]+) [^\n]*\},(\d+),(\d+),(\d+),', re.MULTILINE)


def header_text(file):
    if file.is_file():
        return file.read_text(encoding='utf-8')
    with tarfile.open(str(file) + '.tgz', 'r:gz') as archive:
        return archive.extractfile(file.name).read().decode('utf-8')


def item_definition_files(root):
    source = (root / 'generated.inc').read_text(encoding='utf-8')
    return [root / name for name in INCLUDE.findall(source)]

def source_item_rows(source):
    items = source / 'src/systems/model/buildings/items'
    return {name: (int(offset), int(vertices), int(indices))
            for file in item_definition_files(items)
            for name, offset, vertices, indices in ITEM.findall(header_text(file))}


def model_rows(path, buildings):
    if path.stem == 'camp_buildings':
        source = (buildings / 'building_model_data.inc').read_text(encoding='utf-8')
        table = re.search(r'static const CampMeshSource camp_sources\[\]=\{\n(.*?)\n\};', source, re.S)
        if not table:
            raise ValueError('Missing camp mesh directory')
        return [tuple(map(int, values)) for values in
                re.findall(r'^\{(\d+),(\d+),(\d+),[^}]+\},$', table[1], re.M)]
    if path.stem == 'roof_ornaments':
        source = (buildings / 'items/roofs/ornaments.inc').read_text(encoding='utf-8')
        rows = re.findall(r'^\s*ORNAMENT\(\d+,"[^"]+","[^"]+",[12],(\d+),(\d+),(\d+),', source, re.M)
        if not rows:
            raise ValueError('Missing roof ornament mesh directory')
        return sorted({tuple(map(int, row)) for row in rows})
    if path.stem == 'building_item_variants':
        source = (buildings / 'items/laboratory_layouts.inc').read_text(encoding='utf-8')
        rows = re.findall(r'^static const QlcgBuildingItem layout_variant_\d+=\{[^\n]*\},(\d+),(\d+),(\d+),', source, re.M)
        if not rows:
            raise ValueError('Missing building variant mesh directory')
        return sorted({tuple(map(int, row)) for row in rows})
    if path.parent.name == 'manors':
        family = path.stem.split('_')[0]
        files = [buildings / family / path.stem / 'manor' / 'models.inc']
        pattern = MODEL
    elif path.stem == 'building_items':
        rows = [tuple(map(int, match[1:])) for file in item_definition_files(buildings / 'items')
                for match in ITEM.findall(header_text(file))]
        for file in item_definition_files(buildings / 'items'):
            rows.extend(tuple(map(int,m)) for m in re.findall(r'/\* reserved_mesh\((\d+),(\d+),(\d+)\) \*/',header_text(file)))
        return sorted(set(rows))
    else:
        source = (buildings / path.with_suffix('.inc').name).read_text(encoding='utf-8')
        files = [buildings / name for name in INCLUDE.findall(source)
                 if name.endswith('/models.inc')]
        pattern = MODEL
    rows = [tuple(map(int, match)) for file in files
            for match in pattern.findall(header_text(file))]
    if path.parent.name != 'manors':
        rows.extend(tuple(map(int,m)) for m in MODEL.findall(source))
    return sorted(set(rows))


def transform(raw, vertices, width):
    split = vertices * 12
    planes = b''.join(raw[lane:split:12] for lane in range(12))
    values = array('H' if width == 2 else 'I')
    values.frombytes(raw[split:])
    if sys.byteorder != 'little':
        values.byteswap()
    mask = (1 << (width * 8)) - 1
    previous = 0
    for i, value in enumerate(values):
        values[i] = (value - previous) & mask
        previous = value
    if sys.byteorder != 'little':
        values.byteswap()
    deltas = values.tobytes()
    return planes + b''.join(deltas[lane::width] for lane in range(width))


def mesh_rows(path: Path, source: Path):
    buildings = source / 'src/systems/model/buildings'
    return model_rows(path, buildings)


def read_exact(stream, length):
    data = stream.read(length)
    if len(data) != length:
        raise ValueError(f'{stream.name}: truncated mesh pack')
    return data


def validate_recipe(data, target, sources):
    cursor = 0

    def take(count):
        nonlocal cursor
        end = cursor + count * 4
        if end > len(data):
            raise ValueError('Truncated building reference recipe')
        values = struct.unpack_from(f'<{count}I', data, cursor)
        cursor = end
        return values

    instances, = take(1)
    if not 0 < instances <= (len(data) - 8) // 92:
        raise ValueError('Invalid building instance count')
    index_counts = []
    for _ in range(instances):
        index, *_, palette = take(23)
        if index >= len(sources) or any(color > 0xffffff for color in take(palette * 2)):
            raise ValueError('Invalid building reference or palette')
        index_counts.append(sources[index][2])
    runs, = take(1)
    previous = 0
    if not runs or cursor + runs * 20 != len(data):
        raise ValueError('Invalid building reference run count')
    for _ in range(runs):
        start, count, instance, first, _ = take(5)
        if (not count or start < previous or start + count > target[2]
                or instance >= instances or first + count > index_counts[instance]):
            raise ValueError('Invalid building reference run')
        previous = start + count


def validate_recipe_payload(data, offsets, rows, sources):
    if not data.startswith(b'BPG1'):
        if len(offsets) != 1:
            raise ValueError('Standalone recipe shared by several meshes')
        validate_recipe(data, rows[offsets[0]], sources)
        return
    count, = UINT32.unpack_from(data, 4)
    end = 8 + count * REFERENCE_MEMBER.size
    if (not 0 < count <= REFERENCE_PAGE_MEMBERS or count != len(offsets)
            or not end <= len(data) <= REFERENCE_PAGE_BYTES):
        raise ValueError('Invalid building reference page size')
    for index, expected in enumerate(offsets):
        offset, begin, length = REFERENCE_MEMBER.unpack_from(data, 8 + index * REFERENCE_MEMBER.size)
        if offset != expected or begin != end or length < 8 or length % 4 or length > len(data) - begin:
            raise ValueError('Invalid building reference page member')
        end = begin + length
        validate_recipe(memoryview(data)[begin:end], rows[offset], sources)
    if end != len(data):
        raise ValueError('Unexpected building reference page trailer')


def validate_references(path, stream, length, rows, items):
    if length < HEADER.size + REFERENCE_FOOTER.size or items is None:
        raise ValueError(f'{path}: missing building reference directory or item index')
    stream.seek(length - REFERENCE_FOOTER.size)
    tag, dictionary, table, count = REFERENCE_FOOTER.unpack(read_exact(stream, REFERENCE_FOOTER.size))
    if (tag != b'BRF1' or not HEADER.size <= dictionary < table or not 0 < count <= len(rows)
            or table + count * REFERENCE_ROW.size + REFERENCE_FOOTER.size != length):
        raise ValueError(f'{path}: invalid building reference footer')
    stream.seek(dictionary)
    entries, = UINT32.unpack(read_exact(stream, UINT32.size))
    if not 0 < entries <= MAX_ROWS:
        raise ValueError(f'{path}: invalid reference dictionary count')
    sources = []
    for _ in range(entries):
        name_size = read_exact(stream, 1)[0]
        if not 5 < name_size < 160 or stream.tell() + name_size > table:
            raise ValueError(f'{path}: invalid reference item ID length')
        name = read_exact(stream, name_size).decode('ascii')
        if name not in items:
            raise ValueError(f'{path}: unknown reference item {name}')
        sources.append(items[name])
    first_payload = stream.tell()
    stream.seek(table)
    directory = [REFERENCE_ROW.unpack(read_exact(stream, REFERENCE_ROW.size)) for _ in range(count)]
    by_offset = {row[0]: row for row in rows}
    previous = 3
    last_payload = None
    payload_end = first_payload
    for offset, payload, stored, raw, _ in directory:
        if (offset <= previous or offset not in by_offset or not 8 <= raw <= MAX_MESH or raw % 4
                or not 0 < stored <= MAX_MESH or not first_payload <= payload <= table - stored
                or (payload < payload_end and (payload, stored, raw) != last_payload)):
            raise ValueError(f'{path}: invalid reference recipe at mesh {offset}')
        previous = offset
        last_payload = (payload, stored, raw)
        payload_end = payload + stored
    for (payload, stored, raw), group in groupby(directory, key=lambda row: row[1:4]):
        offsets = [entry[0] for entry in group]
        stream.seek(payload)
        decoder = zlib.decompressobj(wbits=-15)
        try:
            recipe = decoder.decompress(read_exact(stream, stored), raw + 1)
            if len(recipe) != raw or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail:
                raise ValueError('Invalid compressed reference recipe')
            validate_recipe_payload(recipe, offsets, by_offset, sources)
        except (ValueError, zlib.error) as error:
            raise ValueError(f'{path}: mesh {offsets[0]}: {error}') from error
    stream.seek(4)
    return dictionary


def validate_packed(path, stream, magic, length, rows, items=None):
    if magic in REFERENCE_MAGIC:
        length = validate_references(path, stream, length, rows, items)
    pooled = magic in (b'BVP1', b'BVP2', b'BVI1', b'BVI2')
    width = 2 if magic in (b'BVP1', b'BVI1', b'BLZ1') else 4
    stride = 27 if magic in (b'BCF1', b'BCI1') else 12
    header = POOL_HEADER if pooled else HEADER

    def unpack(layout, prefix=b''):
        data = prefix + stream.read(layout.size - len(prefix))
        if len(data) != layout.size:
            raise ValueError(f'{path}: truncated BLM directory')
        return layout.unpack(data)

    _, meshes, raw_size, *pool = unpack(header, magic)
    if meshes != len(rows) or not 4 < raw_size <= MAX_FILE:
        raise ValueError(f'{path}: invalid virtual size or mesh count')
    if pooled:
        unique, page_vertices, pages, ref_width = pool
        if (not 0 < unique * 12 < raw_size or page_vertices != PAGE_VERTICES
                or pages != (unique + PAGE_VERTICES - 1) // PAGE_VERTICES
                or ref_width != (2 if unique <= 65536 else 4)):
            raise ValueError(f'{path}: invalid shared vertex directory')
    else:
        pages = 0
    end_table = header.size + pages * PAGE_ROW.size + meshes * ROW.size
    if end_table > length:
        raise ValueError(f'{path}: truncated BLM directory')

    def payload_valid(offset, stored, uncompressed):
        if offset < end_table or not 0 < stored <= uncompressed or offset + stored > length:
            raise ValueError(f'{path}: invalid payload range at {offset}')

    for page in range(pages):
        offset, stored, _ = unpack(PAGE_ROW)
        payload_valid(offset, stored & 0x7fffffff, min(PAGE_VERTICES, unique - page * PAGE_VERTICES) * 12)
    virtual = 4
    for expected in rows:
        offset, nv, ni, payload, stored, _ = unpack(ROW)
        mesh_size = nv * stride + ni * width
        if ((offset, nv, ni) != expected or offset != virtual or not nv
                or not ni or ni % 3 or mesh_size > MAX_MESH):
            raise ValueError(f'{path}: invalid virtual mesh at {offset}')
        payload_valid(payload, stored, nv * ref_width + ni * width if pooled else mesh_size)
        virtual += mesh_size
    if virtual != raw_size:
        raise ValueError(f'{path}: unexpected virtual size {virtual}, expected {raw_size}')


def pack_blm(path: Path, target: Path, rows, items=None):
    raw_size = path.stat().st_size
    if not 0 < len(rows) <= MAX_ROWS or not 4 < raw_size <= MAX_FILE:
        raise ValueError(f'{path}: invalid BLM size or mesh count')
    with path.open('rb') as raw:
        magic = raw.read(4)
        if magic in REFERENCE_MAGIC or magic in (b'BVP1', b'BVP2', b'BLZ1', b'BLZ2', b'BCF1'):
            validate_packed(path, raw, magic, raw_size, rows, items)
            shutil.copyfile(path, target)
            return
    with path.open('rb') as raw, target.open('w+b') as packed:
        magic = raw.read(4)
        if magic not in (b'BLM1', b'BLM2'):
            raise ValueError(f'{path}: unknown BLM encoding')
        width = 2 if magic == b'BLM1' else 4
        packed.write(HEADER.pack(b'BLZ' + magic[3:], len(rows), raw_size))
        packed.seek(HEADER.size + ROW.size * len(rows))
        index = bytearray()
        payloads = {}
        for offset, vertices, indices in rows:
            size = vertices * 12 + indices * width
            if (raw.tell() != offset or not vertices or not indices or indices % 3
                    or size > MAX_MESH or offset + size > raw_size):
                raise ValueError(f'{path}: invalid mesh at {offset}')
            data = raw.read(size)
            compressor = zlib.compressobj(level=6, wbits=-15)
            encoded = compressor.compress(transform(data, vertices, width)) + compressor.flush()
            if len(encoded) >= size:
                encoded = data
            end = packed.tell()
            key = (vertices, indices, len(encoded), hashlib.sha256(encoded).digest())
            payload = payloads.get(key, end)
            if payload != end:
                packed.seek(payload)
                identical = packed.read(len(encoded)) == encoded
                packed.seek(end)
                if not identical:
                    payload = end
            if payload == end:
                packed.write(encoded)
                payloads[key] = payload
            index += ROW.pack(offset, vertices, indices, payload, len(encoded), zlib.crc32(data))
        if raw.tell() != raw_size:
            raise ValueError(f'{path}: unexpected trailing data at {raw.tell()}')
        packed.seek(HEADER.size)
        packed.write(index)
