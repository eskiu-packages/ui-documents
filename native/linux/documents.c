// <documents> on Linux: GTK's file dialogs. Answers go to the "documents" channel
// (src/documents.esk).
#include <stdlib.h>
#include <string.h>
#include "ui_native.h"

typedef struct { int request; GBytes *data; } Request;

static void answer(int request, const char *word, GListModel *files) {
    GString *text = g_string_new(NULL);
    g_string_append_printf(text, "%d %s", request, word);
    for (guint i = 0; files && i < g_list_model_get_n_items(files); i++) {
        GFile *file = G_FILE(g_list_model_get_item(files, i));
        char *path = g_file_get_path(file);
        if (path) {
            char *base = g_path_get_basename(path);
            char *name = g_filename_to_utf8(base, -1, NULL, NULL, NULL);
            for (char *c = name; c && *c; c++) if ((unsigned char)*c < 32) *c = ' ';
            GFileInfo *info = g_file_query_info(file, "standard::size,standard::content-type", G_FILE_QUERY_INFO_NONE, NULL, NULL);
            const char *kind = info ? g_file_info_get_content_type(info) : NULL;
            char *type = kind ? g_content_type_get_mime_type(kind) : NULL;
            g_string_append_printf(text, "\x1e%s\x1f%s\x1f%s\x1f%lld", path, name ? name : base, type ? type : "",
                                   info ? (long long)g_file_info_get_size(info) : -1LL);
            g_free(type);
            if (info) g_object_unref(info);
            g_free(name);
            g_free(base);
        }
        g_free(path);
        g_object_unref(file);
    }
    ui_native_emit("documents", text->str);
    g_string_free(text, TRUE);
}

static void failed(Request *request, GError *error) {
    answer(request->request, error && g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED) ? "cancelled" : "failed", NULL);
    if (error) g_error_free(error);
}

static void end(Request *request) {
    if (request->data) g_bytes_unref(request->data);
    g_free(request);
}

static void one(Request *request, const char *word, GFile *file) {
    GListStore *files = g_list_store_new(G_TYPE_FILE);
    g_list_store_append(files, file);
    answer(request->request, word, G_LIST_MODEL(files));
    g_object_unref(files);
}

static void opened(GObject *source, GAsyncResult *result, gpointer data) {
    GError *error = NULL;
    GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), result, &error);
    if (file) { one(data, "ready", file); g_object_unref(file); }
    else failed(data, error);
    end(data);
}

static void opened_many(GObject *source, GAsyncResult *result, gpointer data) {
    GError *error = NULL;
    GListModel *files = gtk_file_dialog_open_multiple_finish(GTK_FILE_DIALOG(source), result, &error);
    if (files) { answer(((Request *)data)->request, "ready", files); g_object_unref(files); }
    else failed(data, error);
    end(data);
}

static void saved(GObject *source, GAsyncResult *result, gpointer data) {
    GError *error = NULL;
    Request *request = data;
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(source), result, &error);
    if (!file) { failed(request, error); end(request); return; }
    gsize length = 0;
    const char *bytes = g_bytes_get_data(request->data, &length);
    if (g_file_replace_contents(file, bytes ? bytes : "", length, NULL, FALSE, G_FILE_CREATE_NONE, NULL, NULL, NULL)) one(request, "saved", file);
    else answer(request->request, "failed", NULL);
    g_object_unref(file);
    end(request);
}

void documents_native_open(int id, const char *types, int multiple) {
    Request *request = g_new0(Request, 1);
    request->request = id;
    GtkFileDialog *dialog = gtk_file_dialog_new();
    if (*types) {
        GtkFileFilter *filter = gtk_file_filter_new();
        GString *shown = g_string_new(NULL);
        char **items = g_strsplit(types, ",", -1);
        for (char **item = items; *item; item++) {
            if (!**item) continue;
            if (strchr(*item, '/')) gtk_file_filter_add_mime_type(filter, *item);
            else gtk_file_filter_add_suffix(filter, *item);
            g_string_append_printf(shown, "%s%s", shown->len ? ", " : "", *item);
        }
        g_strfreev(items);
        gtk_file_filter_set_name(filter, shown->str);
        g_string_free(shown, TRUE);
        GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
        g_list_store_append(filters, filter);
        gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
        gtk_file_dialog_set_default_filter(dialog, filter);
        g_object_unref(filters);
        g_object_unref(filter);
    }
    if (multiple) gtk_file_dialog_open_multiple(dialog, ui_native_window(), NULL, opened_many, request);
    else gtk_file_dialog_open(dialog, ui_native_window(), NULL, opened, request);
    g_object_unref(dialog);
}

void documents_native_save(int id, const char *name, const char *type, const unsigned char *data, int length) {
    (void)type;
    Request *request = g_new0(Request, 1);
    request->request = id;
    request->data = g_bytes_new(data, (gsize)length);
    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_initial_name(dialog, name);
    gtk_file_dialog_save(dialog, ui_native_window(), NULL, saved, request);
    g_object_unref(dialog);
}
