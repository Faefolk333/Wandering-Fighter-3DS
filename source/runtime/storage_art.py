"""Lossless scene-load envelope; decompressed bytes remain the compact WFA."""
import struct,zlib

MAGIC=b'WFZART1\0'
LIMIT=64*1024*1024

def pack(data):
    if not 32<=len(data)<=LIMIT or data[:8]!=b'WFART01\0':
        raise ValueError('expected bounded compact art')
    payload=zlib.compress(data,9)
    header=struct.pack('<8s5I',MAGIC,len(data),len(payload),zlib.crc32(data),zlib.crc32(payload),0)
    return header+struct.pack('<I',zlib.crc32(header))+payload

def unpack(data):
    if len(data)<40:raise ValueError('truncated storage art')
    magic,raw,size,checksum,packed_checksum,reserved,header_checksum=struct.unpack_from('<8s6I',data)
    if (magic!=MAGIC or not 32<=raw<=LIMIT or not 8<=size<=LIMIT-32 or
        size!=len(data)-32 or reserved or zlib.crc32(data[:28])!=header_checksum or
        zlib.crc32(data[32:])!=packed_checksum):raise ValueError('invalid storage art header/payload')
    decoder=zlib.decompressobj()
    try:result=decoder.decompress(data[32:],raw+1)
    except zlib.error as e:raise ValueError('invalid deflate stream')from e
    if (len(result)!=raw or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail or
        zlib.crc32(result)!=checksum or result[:8]!=b'WFART01\0'):
        raise ValueError('invalid decoded art')
    return result
