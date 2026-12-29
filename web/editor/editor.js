// The code editor, which is CodeMirror with colors that fit the page

import { indentWithTab } from '@codemirror/commands';
import { cpp } from '@codemirror/lang-cpp';
import { HighlightStyle, indentUnit, syntaxHighlighting } from '@codemirror/language';
import { forEachDiagnostic, lintGutter, setDiagnostics } from '@codemirror/lint';
import { Compartment, EditorState } from '@codemirror/state';
import { EditorView, keymap } from '@codemirror/view';
import { tags as t } from '@lezer/highlight';
import { basicSetup } from 'codemirror';

const colors = HighlightStyle.define([
  { tag: t.comment, color: '#8fa39f' },
  { tag: [t.string, t.character, t.special(t.string)], color: '#f0b67a' },
  { tag: [t.keyword, t.typeName, t.standard(t.typeName), t.bool, t.null], color: '#7cc7ff' },
  { tag: [t.processingInstruction, t.meta], color: '#d9a5f0' },
  { tag: t.number, color: '#b9e08a' },
  { tag: [t.function(t.variableName), t.function(t.propertyName), t.function(t.definition(t.variableName))], color: '#f5e08a' },
]);
const look = EditorView.theme({
  '&': { color: '#e6ebe9', backgroundColor: '#14191b', fontSize: '15px' },
  '&.cm-focused': { outline: 'none' },
  '.cm-scroller': { colorScheme: 'dark', fontFamily: 'ui-monospace, "Cascadia Code", Consolas, monospace', lineHeight: '1.55' },
  '.cm-content': { caretColor: '#f5d327' },
  '.cm-cursor': { borderLeftColor: '#f5d327', borderLeftWidth: '2px' },
  '.cm-gutters': { backgroundColor: '#14191b', color: '#75827f', border: 'none' },
  '.cm-activeLine, .cm-activeLineGutter': { backgroundColor: '#ffffff0d' },
  '&.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground, .cm-selectionBackground': { backgroundColor: '#2f5f7d' },
  '.cm-matchingBracket, &.cm-focused .cm-matchingBracket': { backgroundColor: '#3f6b52', outline: 'none' },
  '.cm-nonmatchingBracket, &.cm-focused .cm-nonmatchingBracket': { backgroundColor: '#7a2f2a' },
  '.cm-selectionMatch': { backgroundColor: '#ffffff1f' },
  '.cm-lintRange-error': { backgroundImage: 'none', textDecoration: 'underline wavy #ff5a4d 2px', textUnderlineOffset: '4px', textDecorationSkipInk: 'none' },
  '.cm-lintRange-warning': { backgroundImage: 'none', textDecoration: 'underline wavy #f5b327 2px', textUnderlineOffset: '4px', textDecorationSkipInk: 'none' },
  '.cm-tooltip, .cm-panels': { backgroundColor: '#fbfaf6', color: '#1d2426', border: 'none', borderRadius: '8px' },
  '.cm-tooltip': { boxShadow: '0 4px 16px #0008', overflow: 'hidden', maxWidth: 'min(460px, 90vw)' },
  '.cm-diagnostic': { padding: '10px 14px', font: '15px/1.45 "Avenir Next", "Segoe UI", system-ui, sans-serif', whiteSpace: 'normal' },
}, { dark: true });

// parent: where it goes. change(text): after every edit. compile(): Ctrl+Enter or Ctrl+S.
export function createEditor(parent, { change, compile }) {
  const lock = new Compartment(), locked = (yes) => [EditorState.readOnly.of(yes), EditorView.editable.of(!yes)];
  let isLocked = true;
  const run = () => { if (isLocked) return false; compile(); return true; };
  const extensions = () => [
    keymap.of([{ key: 'Mod-Enter', run }, { key: 'Mod-s', run }]), // before the others, which use Ctrl+Enter for a new line
    basicSetup, keymap.of([indentWithTab]), indentUnit.of('  '), cpp(), syntaxHighlighting(colors), look, lintGutter(),
    lock.of(locked(isLocked)),
    EditorView.contentAttributes.of({ 'aria-label': 'The code', spellcheck: 'false', autocapitalize: 'off', autocorrect: 'off' }),
    EditorView.updateListener.of((u) => { if (u.docChanged) change(u.state.doc.toString()); }),
  ];
  const view = new EditorView({ parent, state: EditorState.create({ extensions: extensions() }) });

  return {
    get text() { return view.state.doc.toString(); },
    // A new text also starts a new undo history
    set text(doc) { view.setState(EditorState.create({ doc, extensions: extensions() })); },
    // Like typing it, so that undo brings the old text back
    replace(text) { view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: text } }); },
    lock(yes) { isLocked = yes; view.dispatch({ effects: lock.reconfigure(locked(yes)) }); },
    focus() { view.focus(); },
    // Scrolls to this place inside the editor. Never moves the page itself.
    look(at) {
      const { top } = view.lineBlockAt(Math.min(at, view.state.doc.length));
      requestAnimationFrame(() => view.scrollDOM.scrollTo(0, Math.max(0, top - 60)));
    },
    show(mistakes, draw) {
      const end = view.state.doc.length;
      view.dispatch(setDiagnostics(view.state, mistakes.map((m) => ({
        from: Math.min(m.from, end), to: Math.min(m.to, end), severity: m.serious ? 'error' : 'warning', message: m.text, renderMessage: () => draw(m), mistake: m,
      }))));
    },
    // Goes to a mistake, wherever it has moved to since
    goTo(mistake) {
      forEachDiagnostic(view.state, (d, from) => {
        if (d.mistake === mistake) view.dispatch({ selection: { anchor: from }, effects: EditorView.scrollIntoView(from, { y: 'center' }) });
      });
      view.focus();
    },
  };
}
