// SPDX-License-Identifier: GPL-3.0-or-later
// A dialog's window. There is none: the native app places, sizes and styles the dialog itself, so what a
// plugin sets here (a rounded background, a size, dimming) changes nothing. Dialog.getWindow() is not null,
// as on Android once a dialog exists.
package android.view;

import android.graphics.drawable.Drawable;

public class Window {
    public static final int FEATURE_NO_TITLE = 1;

    private int features;

    public boolean requestFeature(int featureId) {
        features |= 1 << featureId;
        return true;
    }

    public final boolean hasFeature(int feature) {
        return (features & (1 << feature)) != 0;
    }

    public void setBackgroundDrawable(Drawable drawable) {}

    public void setBackgroundDrawableResource(int resId) {}

    public void setLayout(int width, int height) {}

    public void setGravity(int gravity) {}

    public void setDimAmount(float amount) {}

    public void setElevation(float elevation) {}

    public void setFlags(int flags, int mask) {}

    public void addFlags(int flags) {}

    public void clearFlags(int flags) {}

    public void setSoftInputMode(int mode) {}

    public void setWindowAnimations(int resId) {}
}
