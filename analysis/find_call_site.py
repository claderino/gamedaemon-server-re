import capstone
raw=open(r'C:\serverside_re\game\analysis\mem\image.raw','rb').read()
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64)
rva=0x28e310
# find call to 0x52da70 (FUN_7ff78b5e6da0) within function
target=0x7ff78b0c0000+0x52da70
code=raw[rva:rva+0x500]
for i in md.disasm(code,0x7ff78b0c0000+rva):
    if i.mnemonic=='call' and ('0x%x'%target) in i.op_str:
        print('call at RVA %#x' % (i.address-0x7ff78b0c0000))
        start=i.address-0x60
        for j in md.disasm(raw[start-0x7ff78b0c0000: i.address-0x7ff78b0c0000+16],start):
            print('  %08x %-26s %s' % (j.address&0xffffffff,j.bytes.hex(),j.mnemonic+' '+j.op_str))
