import re

files = [
    'src/fp_compression.cpp', 'src/fp_config.cpp', 'src/fp_crypto.cpp',
    'src/fp_decoder.cpp', 'src/fp_fragment.cpp', 'src/fp_log.cpp',
    'src/fp_packet.cpp', 'src/fp_payload.cpp', 'src/fp_protocol.cpp',
    'src/fp_security.cpp', 'src/fp_session.cpp', 'src/fp_stream.cpp',
    'src/fp_utils.cpp'
]

for fpath in files:
    with open(fpath, 'r') as f:
        lines = f.readlines()
    
    new_lines = []
    in_bug_block = False
    
    for line in lines:
        # Check if this line opens a bug-labeled multi-line comment
        # Pattern: line contains /* followed by BUG \d (with no */ on same line)
        stripped = line.strip()
        
        if not in_bug_block and '/*' in line and 'BUG' in line.upper() and re.search(r'BUG\s+\d', line, re.IGNORECASE):
            # This line opens a BUG comment block
            # Rewrite it: remove the BUG label text, keep /* and rest
            cleaned = re.sub(r'BUG\s+\d+[:\s-]*', '', line, flags=re.IGNORECASE)
            cleaned = re.sub(r'To trigger:.*', '', cleaned)
            cleaned = re.sub(r'Fix should be:.*', '', cleaned)
            # Check if the comment is closed on the same line
            if '*/' in cleaned:
                # Single-line /* ... */ with BUG - just remove the BUG text
                new_lines.append(cleaned)
            else:
                # Multi-line comment block - start tracking
                in_bug_block = True
                # Keep the cleaned opening line
                new_lines.append(cleaned)
            continue
        
        if in_bug_block:
            # Inside a bug comment block
            cleaned = re.sub(r'BUG\s+\d+[:\s-]*', '', line, flags=re.IGNORECASE)
            cleaned = re.sub(r'To trigger:.*', '', cleaned)
            cleaned = re.sub(r'Fix should be:.*', '', cleaned)
            new_lines.append(cleaned)
            if '*/' in cleaned:
                in_bug_block = False
            continue
        
        # For single-line // comments with BUG - remove BUG label text
        if re.search(r'BUG\s+\d+', line, re.IGNORECASE) or 'To trigger:' in line or 'Fix should be:' in line:
            cleaned = re.sub(r'BUG\s+\d+[:\s-]*', '', line, flags=re.IGNORECASE)
            cleaned = re.sub(r'To trigger:.*', '', cleaned)
            cleaned = re.sub(r'Fix should be:.*', '', cleaned)
            new_lines.append(cleaned)
            continue
        
        new_lines.append(line)
    
    with open(fpath, 'w') as f:
        f.writelines(new_lines)
    
    print(f'Processed {fpath}: {len(lines)} -> {len(new_lines)} lines')

print('Done')
