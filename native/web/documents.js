// <documents> on the web: a file input, whose files are read into the page's memory, and a
// download. A file's path is a blob: URL, which Image and ui_fetch take too.
mergeInto(LibraryManager.library, {
  documents_native_open: function(request, types, multiple) {
    const files = Module.eskiuDocuments || (Module.eskiuDocuments = new Map());
    const answer = text => Module.uiEmit('documents', `${request} ${text}`);
    const input = document.createElement('input');
    input.type = 'file';
    input.multiple = !!multiple;
    input.accept = UTF8ToString(types).split(',').filter(t => t).map(t => t.includes('/') ? t : '.' + t).join(',');
    input.style.display = 'none';
    document.body.append(input);
    input.addEventListener('cancel', () => { input.remove(); answer('cancelled'); });
    input.addEventListener('change', async () => {
      const picked = [...input.files];
      input.remove();
      if (!picked.length) { answer('cancelled'); return; }
      try {
        const read = await Promise.all(picked.map(file => file.arrayBuffer()));
        answer('ready' + picked.map((file, i) => {
          const url = URL.createObjectURL(file);
          files.set(url, new Uint8Array(read[i]));
          return `\x1e${url}\x1f${file.name.replace(/[\x00-\x1f]/g, ' ')}\x1f${file.type}\x1f${file.size}`;
        }).join(''));
      } catch (error) { answer('failed'); }
    });
    input.click();
  },
  documents_native_save__deps: ['$UTF8ToString'],
  documents_native_save: function(request, name, type, data, length) {
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([HEAPU8.slice(data, data + length)], {type: UTF8ToString(type)}));
    link.download = UTF8ToString(name);
    link.click();
    // The browser reads it after the click.
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
    setTimeout(() => Module.uiEmit('documents', `${request} saved`));
  },
  documents_native_size: function(path) {
    const file = Module.eskiuDocuments?.get(UTF8ToString(path));
    return file ? file.length : -1;
  },
  documents_native_read: function(path, out) {
    HEAPU8.set(Module.eskiuDocuments.get(UTF8ToString(path)), out);
  },
  documents_native_forget: function(path) {
    const url = UTF8ToString(path);
    if (Module.eskiuDocuments?.delete(url)) URL.revokeObjectURL(url);
  },
});
