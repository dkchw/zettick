import QtQuick
import QtTest
import "../../qml"

TestCase {
    name: "PdfWindow"
    when: windowShown
    NoteWindow { id: noteWindow; note: fixture; pdfTools: testPdfTools }

    function test_openDropCopyAndExport() {
        const pdf = findChild(noteWindow, "pdfWindow")
        const tabs = findChild(pdf, "pdfTabs")
        const button = findChild(noteWindow, "overflowButton")
        const pdfButton = findChild(noteWindow, "pdfToolsButton")
        verify(!pdf.visible)
        noteWindow.requestActivate()
        tryCompare(noteWindow, "active", true)
        waitForRendering(button)
        mouseClick(button)
        const menu = findChild(button, "overflowMenu")
        tryCompare(menu, "opened", true)
        compare(menu.count, 1)
        compare(menu.itemAt(0).objectName, "aboutAction")
        menu.close()
        waitForRendering(pdfButton)
        mouseClick(pdfButton)
        tryCompare(pdf, "visible", true)
        compare(tabs.currentIndex, 1)
        pdf.close()
        const file = Qt.resolvedUrl("../fixtures/field-guide.pdf")
        verify(nativeEvidence.dropPdf(noteWindow, file))
        tryCompare(pdf, "visible", true)
        tryCompare(testPdfTools, "pages", 8)
        verify(nativeEvidence.dropPdf(pdf, file))
        tryCompare(testPdfTools, "busy", false)
        mouseClick(tabs.itemAt(0))
        const markdown = findChild(pdf, "outlineMarkdown")
        verify(markdown.text.indexOf("Field notes") > 0)
        mouseClick(findChild(pdf, "outlineNumbers"))
        verify(markdown.text.indexOf("(p. 2)") > 0)
        if (nativeEvidence.isolatedClipboard()) {
            mouseClick(findChild(pdf, "copyOutline"))
            compare(nativeEvidence.clipboardText(), markdown.text)
        }
        verify(nativeEvidence.capture(pdf, "pdf-outline"))
        mouseClick(tabs.itemAt(1))
        const ranges = findChild(pdf, "pdfRanges")
        const exportButton = findChild(pdf, "exportPdf")
        const method = findChild(pdf, "pdfMethod")
        const scope = findChild(pdf, "pdfScope")
        const level = findChild(pdf, "pdfLevel")
        tryCompare(ranges, "count", 4)
        verify(!exportButton.enabled)
        tryVerify(() => ranges.itemAtIndex(1) !== null)
        mouseClick(ranges.itemAtIndex(1))
        tryCompare(exportButton, "enabled", true)
        compare(pdf.outputFolder, testPdfTools.desktop)
        pdf.outputFolder = testPdfOutput
        mouseClick(exportButton)
        tryVerify(() => testPdfTools.message.startsWith("Saved to "))
        verify(testPdfTools.message.indexOf("0002-0004") >= 0)

        mouseClick(ranges.itemAtIndex(2))
        compare(pdf.selectedSections.length, 2)
        mouseClick(ranges.itemAtIndex(1))
        compare(pdf.selectedSections.length, 1)
        mouseClick(ranges.itemAtIndex(1))
        verify(nativeEvidence.capture(pdf, "pdf-multiple"))
        mouseClick(exportButton)
        tryVerify(() => testPdfTools.message.startsWith("Saved to ") && testPdfTools.message.endsWith("-sections"))
        scope.currentIndex = 1
        tryCompare(level, "visible", true)
        compare(level.currentIndex, 0)
        compare(pdf.splitPlan.ranges.length, 4)
        level.currentIndex = 1
        compare(pdf.splitPlan.ranges.length, 3)
        compare(pdf.splitPlan.ranges[1].first, 2)
        compare(pdf.splitPlan.ranges[1].last, 4)
        verify(nativeEvidence.capture(pdf, "pdf-chapters"))
        mouseClick(exportButton)
        tryVerify(() => testPdfTools.message.startsWith("Saved to ") && testPdfTools.message.endsWith("-sections (2)"))
        method.currentIndex = 0
        verify(!level.visible)
        findChild(pdf, "pdfCuts").text = "3, 5"
        compare(pdf.splitPlan.ranges.length, 3)
        verify(nativeEvidence.capture(pdf, "pdf-split"))
        scope.currentIndex = 0
        verify(!exportButton.enabled)
        mouseClick(ranges.itemAtIndex(0))
        findChild(pdf, "pdfCuts").text = "4"
        verify(!exportButton.enabled)
        verify(nativeEvidence.dropPdf(pdf, file))
        tryCompare(testPdfTools, "busy", false)
        compare(pdf.selectedSections.length, 0)
        compare(level.currentIndex, 0)

        const clearButton = findChild(pdf, "clearPdf")
        tryCompare(clearButton, "visible", true)
        tryCompare(clearButton, "enabled", true)
        findChild(pdf, "pdfCuts").text = "4"
        mouseClick(clearButton)
        tryCompare(testPdfTools, "pages", 0)
        compare(testPdfTools.fileName, "")
        compare(testPdfTools.message, "")
        compare(findChild(pdf, "pdfCuts").text, "")
        compare(pdf.selectedSections.length, 0)
        compare(pdf.splitPlan.ranges.length, 0)
        compare(pdf.outputFolder, testPdfOutput)
        verify(!exportButton.enabled)
        tryCompare(clearButton, "visible", false)
        verify(nativeEvidence.dropPdf(pdf, file))
        tryCompare(testPdfTools, "pages", 8)
        tryCompare(clearButton, "visible", true)
        pdf.close()
    }
}
