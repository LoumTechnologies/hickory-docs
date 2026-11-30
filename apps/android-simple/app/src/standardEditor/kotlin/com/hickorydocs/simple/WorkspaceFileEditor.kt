package com.hickorydocs.simple

import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier

@Composable
internal fun WorkspaceFileEditor(
    buffer: DocumentBuffer,
    modifier: Modifier,
    engine: Engine?,
    current: () -> Boolean,
    focus: () -> Unit,
    save: () -> Unit,
    standard: @Composable () -> Unit,
) = standard()
