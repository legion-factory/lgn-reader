#include "EditorLayout.h"

#include <QtGlobal>

EditorLayout EditorLayout::compute(int widgetWidth,
                                   int horizontalInset,
                                   int verticalInset,
                                   int gutterWidth,
                                   bool widthLimited,
                                   int maximumWidth)
{
    EditorLayout layout;
    layout.gutterWidth = qMax(0, gutterWidth);
    layout.topMargin = qMax(0, verticalInset);

    const int inset = qMax(0, horizontalInset);
    const int inner = qMax(0, widgetWidth - layout.gutterWidth);

    if (widthLimited && maximumWidth > 0 && inner > maximumWidth + 2 * inset) {
        const int column = qMax(80, maximumWidth);
        const int leftover = qMax(0, inner - column);
        const int extraLeft = leftover / 2;
        const int extraRight = leftover - extraLeft;
        layout.leftMargin = layout.gutterWidth + extraLeft;
        layout.rightMargin = extraRight;
        layout.textColumnLeft = layout.leftMargin;
        layout.textColumnWidth = column;
    } else {
        layout.leftMargin = layout.gutterWidth + inset;
        layout.rightMargin = inset;
        layout.textColumnLeft = layout.leftMargin;
        layout.textColumnWidth = qMax(0, widgetWidth - layout.leftMargin - layout.rightMargin);
    }
    return layout;
}

int EditorLayout::lineNumberGutterWidth(int digitAdvance, int blockCount, int padding)
{
    int digits = 2;
    int n = qMax(1, blockCount);
    while (n >= 10) {
        n /= 10;
        ++digits;
    }
    const int advance = qMax(1, digitAdvance);
    return padding + advance * digits;
}
