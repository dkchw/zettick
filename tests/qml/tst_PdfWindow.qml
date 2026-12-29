import QtQuick
import QtTest
import "../../qml"

TestCase {
    name: "PdfWindow"
    when: windowShown
    readonly property int pdfTimeout: 60000
    NoteWindow { id: noteWindow; note: fixture; pdfTools: testPdfTools; width: 640; height: 650 }

    function test_openDropCopyAndExport() {
        verify(findChild(noteWindow, "pdfWindow") === null)
        const pdf = findChild(noteWindow, "pdfPane")
        const pdfButton = findChild(noteWindow, "pdfSelector")
        const pdfMenu = findChild(pdfButton, "pdfChoices")
        const modeButton = findChild(noteWindow, "modeSelector")
        const modeMenu = findChild(modeButton, "modeChoices")
        const button = findChild(noteWindow, "overflowButton")
        verify(!noteWindow.pdfActive)
        noteWindow.requestActivate()
        tryCompare(noteWindow, "active", true)
        waitForRendering(button)
        mouseClick(button)
        const menu = findChild(button, "overflowMenu")
        tryCompare(menu, "opened", true)
        compare(menu.count, 1)
        compare(menu.itemAt(0).objectName, "aboutAction")
        menu.close()

        // PDF dropdown sits inline with Outline and Split PDF items and opens inside NoteWindow.
        waitForRendering(pdfButton)
        pdfButton.click()
        tryCompare(pdfMenu, "opened", true)
        compare(pdfMenu.count, 2)
        compare(pdfMenu.itemAt(0).objectName, "pdfOutlineAction")
        compare(pdfMenu.itemAt(1).objectName, "pdfSplitAction")
        mouseClick(pdfMenu.itemAt(1))
        tryCompare(noteWindow, "pdfActive", true)
        compare(noteWindow.pdfTab, 1)
        tryCompare(pdf, "visible", true)

        // Switching back to a note mode returns to the note without opening a second window.
        modeButton.click()
        tryCompare(modeMenu, "opened", true)
        mouseClick(modeMenu.itemAt(0))
        tryCompare(noteWindow, "pdfActive", false)

        const file = Qt.resolvedUrl("../fixtures/field-guide.pdf")
        // Dropping onto the toolbar PDF button opens Split PDF directly (even with MoveAction).
        verify(nativeEvidence.dropPdf(noteWindow, file, pdfButton, Qt.MoveAction))
        tryCompare(noteWindow, "pdfActive", true)
        compare(noteWindow.pdfTab, 1)
        tryCompare(testPdfTools, "pages", 8, pdfTimeout)
        verify(nativeEvidence.dropPdf(noteWindow, file))
        tryCompare(testPdfTools, "busy", false, pdfTimeout)
        // Dropping back onto the note body re-opens PDF tools cleanly.
        modeButton.click()
        tryCompare(modeMenu, "opened", true)
        mouseClick(modeMenu.itemAt(0))
        tryCompare(noteWindow, "pdfActive", false)
        verify(nativeEvidence.dropPdf(noteWindow, file))
        tryCompare(noteWindow, "pdfActive", true)
        tryCompare(testPdfTools, "busy", false, pdfTimeout)

        // Open Outline via PDF dropdown.
        pdfButton.click()
        tryCompare(pdfMenu, "opened", true)
        mouseClick(pdfMenu.itemAt(0))
        tryCompare(noteWindow, "pdfTab", 0)
        const markdown = findChild(pdf, "outlineMarkdown")
        verify(markdown.text.indexOf("Field notes") > 0)
        mouseClick(findChild(pdf, "outlineNumbers"))
        verify(markdown.text.indexOf("(p. 2)") > 0)
        if (nativeEvidence.isolatedClipboard()) {
            mouseClick(findChild(pdf, "copyOutline"))
            compare(nativeEvidence.clipboardText(), markdown.text)
        }
        verify(nativeEvidence.capture(noteWindow, "pdf-outline"))

        // Switch to Split PDF via PDF dropdown.
        pdfButton.click()
        tryCompare(pdfMenu, "opened", true)
        mouseClick(pdfMenu.itemAt(1))
        tryCompare(noteWindow, "pdfTab", 1)
        const ranges = findChild(pdf, "pdfRanges")
        const exportButton = findChild(pdf, "exportPdf")
        const method = findChild(pdf, "pdfMethod")
        const scope = findChild(pdf, "pdfScope")
        const level = findChild(pdf, "pdfLevel")
        const outputMode = findChild(pdf, "pdfOutputMode")
        const changeFolder = findChild(pdf, "changePdfFolder")
        tryCompare(ranges, "count", 4)
        verify(!exportButton.enabled)
        // Defaults to creating a new folder next to the original PDF.
        compare(outputMode.currentIndex, 0)
        verify(pdf.useSourceFolder)
        verify(!changeFolder.visible)
        verify(findChild(pdf, "pdfOutputPath").text.endsWith("field-guide-sections"))
        tryVerify(() => ranges.itemAtIndex(1) !== null)
        mouseClick(ranges.itemAtIndex(1))
        tryCompare(exportButton, "enabled", true)

        // Switch to custom folder so test exports go into testPdfOutput, not tests/fixtures/.
        outputMode.currentIndex = 1
        verify(!pdf.useSourceFolder)
        verify(changeFolder.visible)
        compare(pdf.outputFolder, testPdfTools.desktop)
        pdf.outputFolder = testPdfOutput
        mouseClick(exportButton)
        tryVerify(() => testPdfTools.message.startsWith("Saved to "), pdfTimeout)
        verify(testPdfTools.message.indexOf("0002-0004") >= 0)

        mouseClick(ranges.itemAtIndex(2))
        compare(pdf.selectedSections.length, 2)
        mouseClick(ranges.itemAtIndex(1))
        compare(pdf.selectedSections.length, 1)
        mouseClick(ranges.itemAtIndex(1))
        verify(nativeEvidence.capture(noteWindow, "pdf-multiple"))
        mouseClick(exportButton)
        tryVerify(() => testPdfTools.message.startsWith("Saved to ") && testPdfTools.message.endsWith("-sections"), pdfTimeout)
        scope.currentIndex = 1
        tryCompare(level, "visible", true)
        compare(level.currentIndex, 0)
        compare(pdf.splitPlan.ranges.length, 4)
        level.currentIndex = 1
        compare(pdf.splitPlan.ranges.length, 3)
        compare(pdf.splitPlan.ranges[1].first, 2)
        compare(pdf.splitPlan.ranges[1].last, 4)
        verify(nativeEvidence.capture(noteWindow, "pdf-chapters"))
        mouseClick(exportButton)
        tryVerify(() => testPdfTools.message.startsWith("Saved to ") && testPdfTools.message.endsWith("-sections (2)"), pdfTimeout)
        method.currentIndex = 0
        verify(!level.visible)
        findChild(pdf, "pdfCuts").text = "3, 5"
        compare(pdf.splitPlan.ranges.length, 3)
        verify(nativeEvidence.capture(noteWindow, "pdf-split"))
        scope.currentIndex = 0
        verify(!exportButton.enabled)
        mouseClick(ranges.itemAtIndex(0))
        findChild(pdf, "pdfCuts").text = "4"
        verify(!exportButton.enabled)
        verify(nativeEvidence.dropPdf(noteWindow, file))
        tryCompare(testPdfTools, "busy", false, pdfTimeout)
        compare(pdf.selectedSections.length, 0)
        compare(level.currentIndex, 0)

        const clearButton = findChild(pdf, "clearPdf")
        tryCompare(clearButton, "visible", true)
        tryCompare(clearButton, "enabled", true)
        findChild(pdf, "pdfCuts").text = "4"
        mouseClick(clearButton)
        tryCompare(testPdfTools, "pages", 0, pdfTimeout)
        compare(testPdfTools.fileName, "")
        compare(testPdfTools.message, "")
        compare(findChild(pdf, "pdfCuts").text, "")
        compare(pdf.selectedSections.length, 0)
        compare(pdf.splitPlan.ranges.length, 0)
        compare(pdf.outputFolder, testPdfOutput)
        verify(!exportButton.enabled)
        verify(clearButton.visible)
        tryCompare(clearButton, "enabled", false)
        verify(nativeEvidence.dropPdf(noteWindow, file))
        tryCompare(testPdfTools, "pages", 8, pdfTimeout)
        tryCompare(clearButton, "enabled", true)
        noteWindow.close()
    }
}
