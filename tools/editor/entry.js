// The notes editor: Tiptap (MIT) on ProseMirror (MIT), bundled for the app's plain JS.
import { Editor } from '@tiptap/core';
import StarterKit from '@tiptap/starter-kit';
import { TaskList, TaskItem } from '@tiptap/extension-list';
import Highlight from '@tiptap/extension-highlight';
import { Placeholder, CharacterCount } from '@tiptap/extensions';

/** A notes editor in `element`, filled with `content` (Tiptap JSON). */
export function create(element, { content, placeholder, autofocus, onUpdate, onSelection }) {
  return new Editor({
    element,
    content,
    autofocus: autofocus ?? false,
    extensions: [
      StarterKit.configure({
        heading: { levels: [1, 2, 3] },
        codeBlock: false,
        code: false,
        link: { openOnClick: false, autolink: true, defaultProtocol: 'https', HTMLAttributes: { rel: 'noopener', target: null } },
      }),
      TaskList,
      TaskItem.configure({ nested: true, a11y: { checkboxLabel: (node, checked) => `${checked ? 'انجام شده' : 'انجام نشده'}: ${node.textContent || 'مورد خالی'}` } }),
      Highlight,
      Placeholder.configure({ placeholder }),
      CharacterCount,
    ],
    editorProps: { attributes: { dir: 'rtl', class: 'note-editor', spellcheck: 'false' } },
    onUpdate: ({ editor }) => onUpdate?.(editor),
    onSelectionUpdate: ({ editor }) => onSelection?.(editor),
    onTransaction: ({ editor }) => onSelection?.(editor),
  });
}
