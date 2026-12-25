A text source for OBS with a rich text (WYSIWYG) editor for creating complex texts: different font types within the same text and effects applicable to individual characters, words, paragraphs, or the entire text.
---

## OVERVIEW

### EDITOR (accessed by clicking the "Edit text…" button in the source properties)
- NON-modal window: You can keep working in OBS with the editor open.
- Auto-refresh: Changes are applied live to the scene while you type, so there's no need to close the dialog.
- If the source is deleted while you are editing it, the window closes automatically.
- Full WYSIWYG: The editor uses the same layout (natural width, no wrapping) as the scene render.
- Emoji support.

### EDITING BAR (from left to right)
- CLIPBOARD: Undo (Ctrl+Z), Redo (Ctrl+Shift+Z), Cut, Copy, Paste, Paste without formatting (Ctrl+Shift+V), Select all, and Clear formatting.
- PARAGRAPH:
    - Paragraph alignment.
    - Lists.
    - Word spacing.
    - Line spacing.
    - Vertical alignment.
- INSERT:
    - Special characters (Ctrl+S): Panels for Emojis, Arrows, Music, etc...
    - Tables.
    - Insert date and time (Ctrl+D).
- FONT:
    - Selector with 14 fixed families + "More fonts".
    - Size.
    - Text color.
    - Color gradient.
    - Stroke.
    - Highlight.
- STYLE: Regular, Bold, Italic, Strikethrough, Underline, Underline color, Character spacing, Uppercase/lowercase, and Small caps.

### TABLES
- Insert table… (rows and columns).
- Insert row above/below · Insert column to the left/right.
- Delete row, Delete column, Delete table.
- Table alignment within the document.
- Cell background color.
- Cell border color.

### CONTEXT MENU (right-click in the editor)
- Contains all the buttons from the top bar.

### PERFORMANCE AND MISC.
- Texture rendering: The text is painted into an image at ≥2× resolution (supersampling) and uploaded to the GPU; the box on the canvas keeps its logical size and the text stays sharp when scaled up.
- No automatic line wrapping: Long text stays on a wide line and scales with the transformation, just like OBS's native sources.
- Everything you apply is saved with the source: close OBS and when you reopen it the text comes back the same (including gradients, strokes, tables, and character spacing).
- Interface translated into 9 languages: German · English · Spanish · French · Italian · Japanese · Korean · Russian · Simplified Chinese.
- Fluent icons tinted with the theme color: they adapt to OBS's light/dark theme without restarting.

![Text+](images-readme/Text+.png)
---

## 📜 PERSONAL NOTE
This plugin is and always will be FREE. It is my way of thanking the community for all the contributions from which I have learned so much in my projects.
