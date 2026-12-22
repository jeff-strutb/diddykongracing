#!/bin/sh
# icons.sh: icon.icns (macOS) and icon.ico (Windows) made again from icon.png, the game's icon: 1024x1024,
# to its edges and with no alpha, as iOS, Android and Linux take it. All three are in the repository, so
# this is run only when icon.png is changed. Needs a Mac with Xcode's tools (swift, sips, iconutil) and python3.
#
#   icon.icns   the picture in the Mac's own shape: a rounded square, 824 of 1024, with its shadow
#   icon.ico    the whole square, 16 to 256
set -e
cd "$(dirname "$0")"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

cat > "$T/draw.swift" <<'EOS'
import AppKit
// draw ICON DIR: DIR/mac.png, and DIR/N.png for the .ico's sizes (with an alpha channel: Windows wants 32 bits)
let a = CommandLine.arguments
let icon = NSImage(contentsOfFile: a[1])!
func picture(_ n: Int, _ name: String, _ draw: (NSGraphicsContext) -> Void) {
    let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: n, pixelsHigh: n, bitsPerSample: 8, samplesPerPixel: 4,
                               hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    let g = NSGraphicsContext(bitmapImageRep: rep)!
    NSGraphicsContext.current = g
    g.imageInterpolation = .high
    draw(g)
    try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: "\(a[2])/\(name).png"))
}
picture(1024, "mac") { g in
    let box = NSRect(x: 100, y: 100, width: 824, height: 824)
    let shape = NSBezierPath(roundedRect: box, xRadius: 185, yRadius: 185)
    g.saveGraphicsState()
    let shadow = NSShadow()
    shadow.shadowColor = NSColor(white: 0, alpha: 0.3)
    shadow.shadowBlurRadius = 20
    shadow.shadowOffset = NSSize(width: 0, height: -10)
    shadow.set()
    NSColor.black.setFill()
    shape.fill()
    g.restoreGraphicsState()
    shape.addClip()
    icon.draw(in: box)
}
for n in [16, 24, 32, 48, 64, 128, 256] {
    picture(n, "\(n)") { _ in icon.draw(in: NSRect(x: 0, y: 0, width: n, height: n)) }
}
EOS
swift "$T/draw.swift" icon.png "$T"
mkdir "$T/icon.iconset"
for n in 16 32 128 256 512; do
    sips -z $n $n "$T/mac.png" --out "$T/icon.iconset/icon_${n}x$n.png" >/dev/null
    sips -z $((2 * n)) $((2 * n)) "$T/mac.png" --out "$T/icon.iconset/icon_${n}x$n@2x.png" >/dev/null
done
iconutil -c icns "$T/icon.iconset" -o icon.icns

python3 - "$T" <<'EOP'
# an .ico of .png pictures (Windows Vista and later); a side of 256 is written as 0
import struct, sys
pics = [(n, open(f'{sys.argv[1]}/{n}.png', 'rb').read()) for n in (16, 24, 32, 48, 64, 128, 256)]
at, heads = 6 + 16 * len(pics), b''
for n, d in pics:
    heads += struct.pack('<BBBBHHII', n & 255, n & 255, 0, 0, 1, 32, len(d), at)
    at += len(d)
open('icon.ico', 'wb').write(struct.pack('<HHH', 0, 1, len(pics)) + heads + b''.join(d for _, d in pics))
EOP
echo "made icon.icns, icon.ico"
