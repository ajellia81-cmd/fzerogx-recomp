"""Add an optional prelinked executable path to the pinned portable CMake file."""
from pathlib import Path
import sys

MARKER = '# FZGX_PRELINKED_INPUT_V1'


def prepare(root):
    path = Path(root)/'CMakeLists.txt'
    text = path.read_text()
    if MARKER in text:
        return
    replacements = [
        ('  if(GAME_ISO AND EXISTS "${GAME_ISO}")',
         MARKER+'\n  if(GCN_PRELINKED_DOL AND EXISTS "${GCN_PRELINKED_DOL}")\n'
         '    set(HAVE_GAME_ISO TRUE) # The complete game code is available without a disc.\n'
         '  elseif(GAME_ISO AND EXISTS "${GAME_ISO}")'),
        ('  if(HAVE_GAME_ISO)\n    execute_process(COMMAND ${Python3_EXECUTABLE} ${GCN_RECOMP_DIR}/recomp/extract_dol.py',
         '  if(HAVE_GAME_ISO)\n'
         '    if(GCN_PRELINKED_DOL)\n'
         '      set(RECOMP_DOL "${GCN_PRELINKED_DOL}")\n'
         '      foreach(_sidecar .rels .relocs .syms)\n'
         '        if(NOT EXISTS "${RECOMP_DOL}${_sidecar}")\n'
         '          message(FATAL_ERROR "Incomplete verified private build inputs")\n'
         '        endif()\n'
         '      endforeach()\n'
         '      file(GLOB RECOMP_TOOL_SOURCES ${GCN_RECOMP_DIR}/recomp/*.py ${G_TABLES}/*.txt)\n'
         '      set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${RECOMP_DOL}\n'
         '        ${RECOMP_DOL}.rels ${RECOMP_DOL}.relocs ${RECOMP_DOL}.syms)\n'
         '    else()\n'
         '    execute_process(COMMAND ${Python3_EXECUTABLE} ${GCN_RECOMP_DIR}/recomp/extract_dol.py'),
        ('    execute_process(COMMAND ${Python3_EXECUTABLE} ${GCN_RECOMP_DIR}/recomp/recomp.py',
         '    endif() # ISO extraction or verified prelinked input\n'
         '    execute_process(COMMAND ${Python3_EXECUTABLE} ${GCN_RECOMP_DIR}/recomp/recomp.py'),
    ]
    for old,new in replacements:
        if text.count(old) != 1:
            raise ValueError('Pinned prelinked-build anchor changed')
        text=text.replace(old,new)
    path.write_text(text)


if __name__ == '__main__':
    prepare(sys.argv[1])
