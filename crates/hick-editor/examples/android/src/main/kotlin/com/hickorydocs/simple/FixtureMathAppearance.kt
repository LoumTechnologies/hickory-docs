package com.hickorydocs.simple

import androidx.compose.runtime.compositionLocalOf
import androidx.compose.ui.graphics.Color

internal data class FixtureEditorPalette(val background: Color)
internal val LocalIDEEditorPalette = compositionLocalOf { FixtureEditorPalette(Color.White) }
internal val LocalWorkspaceDark = compositionLocalOf { false }
