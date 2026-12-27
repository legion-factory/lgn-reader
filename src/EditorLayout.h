#pragma once

/// Pure layout helpers for the editor gutter and centered text column.
/// Kept free of widgets so unit tests can cover resize / preference combinations.
struct EditorLayout
{
    int gutterWidth = 0;
    int leftMargin = 0;
    int rightMargin = 0;
    int topMargin = 0;
    int textColumnLeft = 0;
    int textColumnWidth = 0;

    /// Compute viewport margins so the text column is centered when width is limited,
    /// with the line-number gutter sitting immediately left of the text column.
    static EditorLayout compute(int widgetWidth,
                                int horizontalInset,
                                int verticalInset,
                                int gutterWidth,
                                bool widthLimited,
                                int maximumWidth);

    /// Digit width * digit count + padding, with a minimum of 2 digits.
    static int lineNumberGutterWidth(int digitAdvance, int blockCount, int padding = 12);
};
