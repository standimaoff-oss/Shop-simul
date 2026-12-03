#!/usr/bin/env python3
"""Проверка шейдеров игры компилятором glslangValidator в двух вариантах: OpenGL 3.3 (ПК) и OpenGL ES 3.0 (телефон).
Запуск: python3 tools/check_shaders.py   (нужен пакет glslang-tools)"""
import re, subprocess, sys, tempfile, os
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src')
HEAD = {
    'es': {'VS': "#version 300 es\nprecision highp float;\nprecision highp int;\n",
           'FS': "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"},
    'gl': {'VS': "#version 330\n", 'FS': "#version 330\n"},
}
bad = 0
for fn in ('main.cpp', 'models.cpp'):
    src = open(os.path.join(ROOT, fn), encoding='utf-8').read()
    # куски GLSL, общие для нескольких шейдеров, записаны макросами из обычных строк ("..." \ на каждой строке): подставляем их текст
    for mm in re.finditer(r'#define (\w+_GLSL) \\\n((?:\s*".*" \\\n)*\s*".*"\n)', src):
        text = ''.join(bytes(s, 'utf-8').decode('unicode_escape') for s in re.findall(r'"((?:[^"\\]|\\.)*)"', mm.group(2)))
        src = src.replace(')" ' + mm.group(1) + ' R"(', text)
    for m in re.finditer(r'static const char\* ((VS|FS)_\w+) = SHOPSIM_GLSL_(VS|FS) R"\((.*?)\)";', src, re.S):
        name, kind, body = m.group(1), m.group(2), m.group(4)
        for api in ('gl', 'es'):
            with tempfile.NamedTemporaryFile('w', suffix='.vert' if kind == 'VS' else '.frag', delete=False, encoding='utf-8') as f:
                f.write(HEAD[api][kind] + body)
            r = subprocess.run(['glslangValidator', f.name], capture_output=True, text=True)
            os.unlink(f.name)
            ok = r.returncode == 0
            bad += not ok
            print(f"{fn:11s} {name:14s} {api}: {'ok' if ok else 'ОШИБКА'}")
            if not ok: print(r.stdout)
sys.exit(1 if bad else 0)
