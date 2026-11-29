import capstone, sys
raw = open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
rvas = [0x52b4e0,0x554e60,0x5299b0,0x529a50,0x529a70,0x53a000,0x53a020,0x53a0e0,0x53a370,0x53a3f0,0x549a40,0x549a00]
for rva in rvas:
    print('==== RVA %#x ====' % rva)
    code = raw[rva:rva+96]
    for i in md.disasm(code, 0x7ff78b0c0000+rva):
        print('  %08x  %-30s %s' % (i.address & 0xffffffff, i.bytes.hex(), i.mnemonic+' '+i.op_str))
