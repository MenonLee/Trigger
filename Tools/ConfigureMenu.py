# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Set only the startup map keys, preserving unrelated local engine settings."""
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
path = root / 'Config/DefaultEngine.ini'
text = path.read_text(encoding='utf-8-sig')
section = '[/Script/EngineSettings.GameMapsSettings]'
start = text.find(section)
if start < 0:
    text += '\n' + section + '\n'
    start = text.index(section)
end = text.find('\n[', start + len(section))
if end < 0:
    end = len(text)
block = text[start:end]
for key in ('GameDefaultMap', 'EditorStartupMap'):
    line = key + '=/Game/Game/Maps/Trigger_Menu.Trigger_Menu'
    block = re.sub(r'^' + key + r'=.*$', line, block, flags=re.M) if re.search(r'^' + key + '=', block, re.M) else block.rstrip() + '\n' + line + '\n'
text = text[:start] + block + text[end:]
path.write_text(text, encoding='utf-8')
print('Startup maps set to Trigger_Menu; other engine settings preserved.')
# [AI] 끝
