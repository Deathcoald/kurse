#include <gtk/gtk.h>
#include <cstdio>
#include <string>

GtkWidget *text_view;
GtkWidget *check_deps;
GtkWidget *check_compare;
GtkWidget *check_profile;
GtkWidget *check_verbose;

std::string selected_file;

static void append_text(const std::string& text) {
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(buffer, &end);
    gtk_text_buffer_insert(buffer, &end, text.c_str(), -1);
}

static void on_open_clicked(GtkButton*, gpointer) {
    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Select ELF file",
        nullptr,
        GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancel", GTK_RESPONSE_CANCEL,
        "_Open", GTK_RESPONSE_ACCEPT,
        nullptr
    );

    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), "homework/kurse");


    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        selected_file = filename;
        g_free(filename);
        append_text("Selected file: " + selected_file + "\n");
    }

    gtk_widget_destroy(dialog);
}

static void on_run_clicked(GtkButton*, gpointer) {
    if (selected_file.empty()) {
        append_text("No ELF file selected\n");
        return;
    }

    std::string cmd = "../build/fastelf "; 

    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check_deps)))
        cmd += "--deps-graph ";
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check_compare)))
        cmd += "--compare-with-ld ";
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check_profile)))
        cmd += "--profile ";
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(check_verbose)))
        cmd += "--verbose ";

    cmd += selected_file + " 2>&1";

    append_text("\n=== Running FastELF ===\n");

    FILE *pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        append_text("Failed to run fastelf\n");
        return;
    }

    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe)) {
        append_text(buffer);
    }

    pclose(pipe);
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "FastELF GUI");
    gtk_window_set_default_size(GTK_WINDOW(window), 800, 600);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), nullptr);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    GtkWidget *btn_open = gtk_button_new_with_label("Open ELF");
    GtkWidget *btn_run  = gtk_button_new_with_label("Run");

    check_deps    = gtk_check_button_new_with_label("Show dependency graph");
    check_compare = gtk_check_button_new_with_label("Compare with ld.so");
    check_profile = gtk_check_button_new_with_label("Profile execution");
    check_verbose = gtk_check_button_new_with_label("Verbose output");

    text_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view), FALSE);

    GtkWidget *scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), text_view);

    gtk_box_pack_start(GTK_BOX(vbox), btn_open, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), check_deps, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), check_compare, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), check_profile, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), check_verbose, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), btn_run, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), scroll, TRUE, TRUE, 0);

    g_signal_connect(btn_open, "clicked", G_CALLBACK(on_open_clicked), nullptr);
    g_signal_connect(btn_run, "clicked", G_CALLBACK(on_run_clicked), nullptr);

    gtk_widget_show_all(window);
    gtk_main();

    return 0;
}
