"""Create a minimal, offline EPUB 2 white page for a physical display comparison."""
from pathlib import Path
import xml.etree.ElementTree as ET
import zipfile

files = {
    'mimetype': 'application/epub+zip',
    'META-INF/container.xml': '''<?xml version="1.0" encoding="UTF-8"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>''',
    'OEBPS/content.opf': '''<?xml version="1.0" encoding="UTF-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="BookId">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
<dc:title>KoboChess - White Page</dc:title><dc:language>en</dc:language>
<dc:creator>KoboChess</dc:creator>
<dc:identifier id="BookId">urn:uuid:c293f131-14de-4e4b-b3b3-772232033001</dc:identifier>
</metadata>
<manifest><item id="page" href="white.xhtml" media-type="application/xhtml+xml"/>
<item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/></manifest>
<spine toc="ncx"><itemref idref="page"/></spine>
</package>''',
    'OEBPS/toc.ncx': '''<?xml version="1.0" encoding="UTF-8"?>
<ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1">
<head><meta name="dtb:uid" content="urn:uuid:c293f131-14de-4e4b-b3b3-772232033001"/>
<meta name="dtb:depth" content="1"/><meta name="dtb:totalPageCount" content="0"/>
<meta name="dtb:maxPageNumber" content="0"/></head>
<docTitle><text>KoboChess - White Page</text></docTitle>
<navMap><navPoint id="page" playOrder="1"><navLabel><text>White page</text></navLabel>
<content src="white.xhtml"/></navPoint></navMap></ncx>''',
    'OEBPS/white.xhtml': '''<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml"><head><title>White page</title>
<style type="text/css">@page { margin: 0; } html, body { margin: 0; padding: 0;
background: #ffffff; color: #ffffff; } p { margin: 0; font-size: 1px; }</style>
</head><body><p>&#160;</p></body></html>'''
}
output = Path(__file__).with_name('KoboChess-White-Page.epub')
with zipfile.ZipFile(output, 'w') as archive:
    for name, text in files.items():
        if name != 'mimetype':
            ET.fromstring(text)
        entry = zipfile.ZipInfo(name)
        entry.external_attr = 0o100644 << 16
        archive.writestr(entry, text.encode('utf-8'), compress_type=zipfile.ZIP_STORED
                         if name == 'mimetype' else zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(output) as archive:
    assert archive.testzip() is None
    assert archive.infolist()[0].filename == 'mimetype'
    assert archive.infolist()[0].compress_type == zipfile.ZIP_STORED
    assert archive.read('mimetype') == b'application/epub+zip'
print('Created and structurally validated', output)
