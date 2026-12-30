/*
 * build_vsix.js
 * Package the extension as luabnm-<version>.vsix without external tools.
 */

const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

const root = path.resolve(__dirname, '..');
const manifest = JSON.parse(fs.readFileSync(path.join(root, 'package.json'), 'utf8'));
const out_dir = path.resolve(process.argv[2] || path.join(root, 'dist'));
const out_file = path.join(out_dir, `${manifest.name}-${manifest.version}.vsix`);

const include = ['package.json', 'language-configuration.json', 'README.md', 'CHANGELOG.md', 'LICENSE.txt', 'src', 'syntaxes', 'snippets'];

const table = (() => {
    const t = new Uint32Array(256);
    for (let n = 0; n < 256; ++n) {
        let c = n;
        for (let k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
        t[n] = c >>> 0;
    }
    return t;
})();

function crc32(buffer) {
    let c = 0xffffffff;
    for (const byte of buffer) c = table[(c ^ byte) & 0xff] ^ (c >>> 8);
    return (c ^ 0xffffffff) >>> 0;
}

function collect(entry, prefix, files) {
    const full = path.join(root, entry);
    if (!fs.existsSync(full)) return;
    if (fs.statSync(full).isDirectory()) {
        for (const name of fs.readdirSync(full).sort()) collect(path.join(entry, name), prefix, files);
    } else {
        files.push({ name: prefix + entry.split(path.sep).join('/'), data: fs.readFileSync(full) });
    }
}

function xml_escape(text) {
    return String(text).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
}

function vsix_manifest() {
    return `<?xml version="1.0" encoding="utf-8"?>
<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011">
  <Metadata>
    <Identity Language="en-US" Id="${xml_escape(manifest.name)}" Version="${xml_escape(manifest.version)}" Publisher="${xml_escape(manifest.publisher)}"/>
    <DisplayName>${xml_escape(manifest.displayName)}</DisplayName>
    <Description xml:space="preserve">${xml_escape(manifest.description)}</Description>
    <Tags>lua,luabnm,unity,il2cpp</Tags>
    <Categories>${xml_escape(manifest.categories.join(','))}</Categories>
    <GalleryFlags>Public</GalleryFlags>
    <Properties>
      <Property Id="Microsoft.VisualStudio.Code.Engine" Value="${xml_escape(manifest.engines.vscode)}"/>
      <Property Id="Microsoft.VisualStudio.Code.ExtensionDependencies" Value=""/>
      <Property Id="Microsoft.VisualStudio.Code.ExtensionPack" Value=""/>
      <Property Id="Microsoft.VisualStudio.Code.ExtensionKind" Value="workspace"/>
      <Property Id="Microsoft.VisualStudio.Code.LocalizedLanguages" Value=""/>
    </Properties>
    <License>extension/LICENSE.txt</License>
  </Metadata>
  <Installation><InstallationTarget Id="Microsoft.VisualStudio.Code"/></Installation>
  <Dependencies/>
  <Assets>
    <Asset Type="Microsoft.VisualStudio.Code.Manifest" Path="extension/package.json" Addressable="true"/>
    <Asset Type="Microsoft.VisualStudio.Services.Content.Details" Path="extension/README.md" Addressable="true"/>
    <Asset Type="Microsoft.VisualStudio.Services.Content.License" Path="extension/LICENSE.txt" Addressable="true"/>
  </Assets>
</PackageManifest>`;
}

const content_types = `<?xml version="1.0" encoding="utf-8"?>
<Types>
  <Default Extension=".json" ContentType="application/json"/>
  <Default Extension=".js" ContentType="application/javascript"/>
  <Default Extension=".md" ContentType="text/markdown"/>
  <Default Extension=".txt" ContentType="text/plain"/>
  <Default Extension=".vsixmanifest" ContentType="text/xml"/>
</Types>`;

function write_zip(files, destination) {
    const parts = [];
    const central = [];
    let offset = 0;
    const stamp = new Date();
    const dos_time = (stamp.getHours() << 11) | (stamp.getMinutes() << 5) | (stamp.getSeconds() >> 1);
    const dos_date = ((stamp.getFullYear() - 1980) << 9) | ((stamp.getMonth() + 1) << 5) | stamp.getDate();
    for (const file of files) {
        const name = Buffer.from(file.name, 'utf8');
        const packed = zlib.deflateRawSync(file.data, { level: 9 });
        const crc = crc32(file.data);
        const local = Buffer.alloc(30);
        local.writeUInt32LE(0x04034b50, 0);
        local.writeUInt16LE(20, 4);
        local.writeUInt16LE(0x0800, 6);
        local.writeUInt16LE(8, 8);
        local.writeUInt16LE(dos_time, 10);
        local.writeUInt16LE(dos_date, 12);
        local.writeUInt32LE(crc, 14);
        local.writeUInt32LE(packed.length, 18);
        local.writeUInt32LE(file.data.length, 22);
        local.writeUInt16LE(name.length, 26);
        parts.push(local, name, packed);
        const entry = Buffer.alloc(46);
        entry.writeUInt32LE(0x02014b50, 0);
        entry.writeUInt16LE(20, 4);
        entry.writeUInt16LE(20, 6);
        entry.writeUInt16LE(0x0800, 8);
        entry.writeUInt16LE(8, 10);
        entry.writeUInt16LE(dos_time, 12);
        entry.writeUInt16LE(dos_date, 14);
        entry.writeUInt32LE(crc, 16);
        entry.writeUInt32LE(packed.length, 20);
        entry.writeUInt32LE(file.data.length, 24);
        entry.writeUInt16LE(name.length, 28);
        entry.writeUInt32LE(offset, 42);
        central.push(entry, name);
        offset += local.length + name.length + packed.length;
    }
    const directory = Buffer.concat(central);
    const end = Buffer.alloc(22);
    end.writeUInt32LE(0x06054b50, 0);
    end.writeUInt16LE(files.length, 8);
    end.writeUInt16LE(files.length, 10);
    end.writeUInt32LE(directory.length, 12);
    end.writeUInt32LE(offset, 16);
    fs.mkdirSync(path.dirname(destination), { recursive: true });
    fs.writeFileSync(destination, Buffer.concat([...parts, directory, end]));
}

const files = [
    { name: '[Content_Types].xml', data: Buffer.from(content_types) },
    { name: 'extension.vsixmanifest', data: Buffer.from(vsix_manifest()) }
];
for (const entry of include) collect(entry, 'extension/', files);
if (!files.some(file => file.name === 'extension/LICENSE.txt')) {
    const license = path.join(root, '..', 'LICENSE');
    files.push({ name: 'extension/LICENSE.txt', data: fs.existsSync(license) ? fs.readFileSync(license) : Buffer.from('GPL-3.0-or-later') });
}
write_zip(files, out_file);
console.log(`${path.relative(process.cwd(), out_file)}  ${fs.statSync(out_file).size.toLocaleString()} bytes, ${files.length} files`);
