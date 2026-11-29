import struct, shutil
src = r'C:\serverside_re\game\analysis\mem\GameDaemon.mem.exe'
dst = r'C:\serverside_re\game\analysis\GameDaemon.oracle.dll'
shutil.copyfile(src, dst)
b = bytearray(open(dst, 'rb').read())
pe = struct.unpack_from('<I', b, 0x3c)[0]
ch = struct.unpack_from('<H', b, pe + 22)[0]
struct.pack_into('<H', b, pe + 22, ch | 0x2000)  # IMAGE_FILE_DLL
ep_off = pe + 24 + 16                            # OptionalHeader.AddressOfEntryPoint
print('old entrypoint', hex(struct.unpack_from('<I', b, ep_off)[0]))
struct.pack_into('<I', b, ep_off, 0)
open(dst, 'wb').write(b)
print('wrote', dst, len(b))
