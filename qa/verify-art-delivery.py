from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
from zipfile import ZipFile, ZIP_STORED

qa = Path(__file__).resolve().parent
project = qa.parent.parent
inventory = json.loads((qa / 'artwork-inventory.json').read_text(encoding='utf-8'))
records = []
for arch in ('x64', 'x86'):
    path = project/'La-Taqnat-delivery'/f'La-Taqnat-Release-{arch}.zip'
    with ZipFile(path) as archive:
        assert archive.testzip() is None
        groups = Counter()
        for image in inventory:
            original = (project/image['pack']/image['filename']).read_bytes()
            member = archive.getinfo('La-Taqnat/artwork/'+image['filename'])
            assert member.compress_type == ZIP_STORED and member.compress_size == len(original)
            assert archive.read(member) == original
            assert sha256(original).hexdigest() == image['id']
            groups[image['pack']] += 1
        assert sorted(groups.values()) == [21, 31]
        records.append(dict(architecture=arch, groups=groups, byte_identical=len(inventory),
                            distinct_artwork_ids=len({im['id'] for im in inventory}),
                            stored_without_zip_compression=len(inventory),
                            original_art_bytes=sum(im['bytes'] for im in inventory),
                            zip_bytes=path.stat().st_size, zip_sha256=sha256(path.read_bytes()).hexdigest()))
(qa/'artwork-delivery-check.json').write_text(json.dumps(records,ensure_ascii=False,indent=2),encoding='utf-8')
print('PASS: 104 direct comparisons against the 52 original, stored JPEGs.')
