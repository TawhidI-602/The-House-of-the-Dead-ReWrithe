// mobile (2026-12-17, docs/mobile.md): the phone / tablet build's activity: SDL's own (org.libsdl.app.SDLActivity, from
// the SDL3 source's android-project), landscape, the screen kept on, the display cutout used, immersive (SDL's
// fullscreen); the game files' folder made findable from a PC (as the Quest build does)
package com.tawhid.hotdrewrithe;

import android.content.Context;
import android.media.MediaScannerConnection;
import android.os.Bundle;
import android.util.DisplayMetrics;
import android.view.WindowManager;

import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

public class HotdActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }

    // the picture's own size: the shorter side at most 1080 px (a tablet's 1600 px is 2.2 x the pixels to draw for a
    // 3D game made for 384 lines); the system scales it to the screen, touches arrive in the same units
    @Override
    protected SDLSurface createSDLSurface(Context context) {
        SDLSurface s = super.createSDLSurface(context);
        DisplayMetrics m = context.getResources().getDisplayMetrics();
        int w = Math.max(m.widthPixels, m.heightPixels), h = Math.min(m.widthPixels, m.heightPixels);
        if (h > 1080) {
            w = Math.round(w * 1080f / h);
            h = 1080;
            s.getHolder().setFixedSize(w, h);
        }
        return s;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        // the screen stays on while the game runs (a phone dims and locks otherwise: no touch for minutes in a cut-scene)
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        // the picture under a camera notch / cut-out too (the game's own bars are its black)
        WindowManager.LayoutParams lp = getWindow().getAttributes();
        lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        getWindow().setAttributes(lp);
        try {
            File base = getExternalFilesDir(null);
            if (base == null) return;
            File pc = new File(base, "pc");
            pc.mkdirs();
            File note = new File(base, "PUT YOUR GAME FILES HERE.txt");
            if (!note.exists()) {
                String text = "The House of the Dead: ReWrithe: your own game files go in this folder.\r\n"
                    + "\r\n"
                    + "  hotd.zip   the arcade ROM zip (MAME's \"hotd\" set, revision A), here beside this file\r\n"
                    + "  pc         the 1998 PC game: everything in your installed PC game's folder (THOTD.EXE\r\n"
                    + "             directly in pc or one folder down), or a .zip of it\r\n"
                    + "\r\n"
                    + "The app contains no game data: you need your own legally obtained copies.\r\n"
                    + "settings/hotd.log (made by the game) is the log to send with a bug report.\r\n";
                FileOutputStream out = new FileOutputStream(note);
                out.write(text.getBytes(StandardCharsets.UTF_8));
                out.close();
            }
            MediaScannerConnection.scanFile(this, new String[] {note.getAbsolutePath(), pc.getAbsolutePath()}, null, null);
        } catch (Exception e) {
            // (only a help for finding the folder: the game's own page shows the path)
        }
    }
}
