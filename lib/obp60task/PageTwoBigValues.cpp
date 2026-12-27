#if defined BOARD_OBP60S3 || defined BOARD_OBP40S3

#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "OBPDataOperations.h"
#include "OBPcharts.h"

class PageTwoBigValues : public Page {
private:
    GwLog* logger;

    enum PageMode {
        VALUES,
        VAL1_CHART,
        VAL2_CHART,
        CHARTS
    };
    enum DisplayMode {
        FULL,
        HALF
    };

    static constexpr int YOFFSET = 130; // y offset for display of 2nd boat value
    static constexpr int BIG_FONT = 60; // DSEG7 font size for big display
    static constexpr int BIG_MAX_DIGITS = 4; // more digits -> fall back to font size 42
    static constexpr int MARGIN = 8; // left/right margin
    static constexpr int VALUE_BASELINE = 137; // baseline of the big numbers (upper row)
    static constexpr int TOP_SHIFT = 10; // shift upper row down (keeps status line free)
    static constexpr int LABEL_GAP = 30; // distance between name and unit

    int width; // Screen width
    int height; // Screen height

    bool keylock = false; // Keylock
    PageMode pageMode = VALUES; // Page display mode
    int8_t dataIntv = 1; // Update interval for wind history chart:
                         // (1)|(2)|(3)|(4)|(8) x 240 seconds for 4, 8, 12, 16, 32 min. history chart

    // String lengthformat;
    bool useSimuData;
    bool holdValues;
    String flashLED;
    bool smallDecimals;

    static constexpr int8_t LEFT = 0;
    static constexpr int8_t CENTER = 1;
    static constexpr int8_t RIGHT = 2;

    // Data buffer pointer (owned by HstryBuffers)
    static constexpr int NUMVALUES = 2; // two data values in this page
    RingBuffer<uint16_t>* dataHstryBuf[NUMVALUES] = { nullptr };
    std::unique_ptr<Chart> dataChart[NUMVALUES]; // Chart object

    // Old values for hold function
    String sValueOld[NUMVALUES] = { "", "" };
    String unitOld[NUMVALUES] = { "", "" };

    // print text right aligned at x = width - MARGIN
    void printRightAligned(const String& text, int y)
    {
        int16_t x1, y1;
        uint16_t w, h;
        getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        getdisplay().setCursor(width - MARGIN - w - x1, y);
        getdisplay().print(text);
    }

    // display data values in display <mode> [FULL|HALF]
    // upper row: name/unit left, number right
    // lower row: name/unit right, number left
    void showData(const std::vector<GwApi::BoatValue*>& bValue, DisplayMode mode)
    {
        (void)mode; // separator line removed, mode currently unused

        int valueX, valueY;
        int DsegFontSize;

        getdisplay().setTextColor(commonData->fgcolor);
        int numValues = bValue.size(); // do we have to handle 1 or 2 values?

        for (int i = 0; i < numValues; i++) {
            int yOffset = YOFFSET * i + (i == 0 ? TOP_SHIFT : 0); // only the upper row is shifted down
            bool mirrored = (i == 1); // lower row: label right, number left
            String name = xdrDelete(bValue[i]->getName()); // Value name
            name = name.substring(0, 6); // String length limit for value name
            bool valid = bValue[i]->valid; // Valid information
            String sValue = formatValue(bValue[i], *commonData).svalue; // Formatted value as string including unit conversion and switching decimal places
            String unit = formatValue(bValue[i], *commonData).unit; // Unit of value
            String unitShown = holdValues ? unitOld[i] : unit;

            // Name and unit: small font
            // upper row: name on top, unit directly below
            // lower row: unit on the baseline, name directly above
            int nameY = mirrored ? (VALUE_BASELINE - LABEL_GAP + yOffset) : (60 + yOffset);
            int unitY = mirrored ? (VALUE_BASELINE + yOffset) : (60 + LABEL_GAP + yOffset);

            getdisplay().setFont(&Ubuntu_Bold12pt8b);
            if (mirrored) {
                printRightAligned(name, nameY);
                printRightAligned(unitShown, unitY);
            } else {
                getdisplay().setCursor(MARGIN, nameY);
                getdisplay().print(name);
                getdisplay().setCursor(MARGIN, unitY);
                getdisplay().print(unitShown);
            }

            String shown = (!holdValues || useSimuData) ? sValue : sValueOld[i];

            // Remove leading placeholders ('!' = blank digit in DSEG7, or spaces)
            unsigned int s = 0;
            while (s < shown.length() && (shown[s] == '!' || shown[s] == ' ')) {
                s++;
            }
            shown = shown.substring(s);

            // Number: upper row right aligned, lower row left aligned
            valueX = mirrored ? MARGIN : (width - MARGIN);
            if (bValue[i]->getFormat() == "formatLatitude" || bValue[i]->getFormat() == "formatLongitude") {
                valueY = VALUE_BASELINE + yOffset;
                DsegFontSize = 20;
            } else if (bValue[i]->getFormat() == "formatTime" || bValue[i]->getFormat() == "formatDate") {
                valueY = VALUE_BASELINE - 20 + yOffset;
                DsegFontSize = 20;
            } else { // Default: as big as possible, fall back to 42 for long values
                valueY = VALUE_BASELINE + yOffset;
                int cells = 0;
                for (unsigned int c = 0; c < shown.length(); c++) {
                    char ch = shown[c];
                    if (ch != '.' && ch != ':' && ch != ' ') {
                        cells++;
                    }
                }
                DsegFontSize = (cells <= BIG_MAX_DIGITS) ? BIG_FONT : 42;
            }

            printBoatValue(shown, valueX, valueY, mirrored ? LEFT : RIGHT, DsegFontSize, smallDecimals);

            if (valid == true) {
                sValueOld[i] = sValue; // Save the old value
                unitOld[i] = unit; // Save the old unit
            }
        }
    }

public:
    PageTwoBigValues(CommonData& common)
    {
        commonData = &common;
        logger = commonData->logger;
        LOG_DEBUG(GwLog::LOG, "Instantiate PageTwoBigValues");

        width = getdisplay().width(); // Screen width
        height = getdisplay().height(); // Screen height
        getdisplay().setTextWrap(false);

        // Get config data
        useSimuData = commonData->config->getBool(commonData->config->useSimuData);
        holdValues = commonData->config->getBool(commonData->config->holdvalues);
        flashLED = commonData->config->getString(commonData->config->flashLED);
        smallDecimals = commonData->config->getBool(commonData->config->smallDecimals);
    }

    virtual void setupKeys()
    {
        Page::setupKeys();

#if defined BOARD_OBP60S3
        constexpr int ZOOM_KEY = 4;
#elif defined BOARD_OBP40S3
        constexpr int ZOOM_KEY = 1;
#endif

        if (dataHstryBuf[0] || dataHstryBuf[1]) { // show "Mode" key only if at least 1 chart supported boat data type is available
            commonData->keydata[0].label = "MODE";
            if (pageMode != VALUES) { // show "ZOOM" key only if chart is visible
                commonData->keydata[ZOOM_KEY].label = "ZOOM";
            } else {
                commonData->keydata[ZOOM_KEY].label = "";
            }
        } else {
            commonData->keydata[0].label = "";
            commonData->keydata[ZOOM_KEY].label = "";
        }
    }

    // Key functions
    virtual int handleKey(int key)
    {
        if (dataHstryBuf[0] || dataHstryBuf[1]) { // if at least 1 boat data type supports charts

            // Set page mode: value | value/half chart | full charts
            if (key == 1) {
                switch (pageMode) {

                case VALUES:

                    if (dataHstryBuf[0]) {
                        pageMode = VAL1_CHART;
                    } else if (dataHstryBuf[1]) {
                        pageMode = VAL2_CHART;
                    }
                    break;

                case VAL1_CHART:

                    if (dataHstryBuf[1]) {
                        pageMode = VAL2_CHART;
                    } else {
                        pageMode = CHARTS;
                    }
                    break;

                case VAL2_CHART:
                    pageMode = CHARTS;
                    break;

                case CHARTS:
                    pageMode = VALUES;
                    break;
                }
                setupKeys(); // Adjust key definition depending on <pageMode> and chart-supported boat data type
                return 0; // Commit the key
            }

            // Set time frame to show for chart
#if defined BOARD_OBP60S3
            if (key == 5 && pageMode != VALUES) {
#elif defined BOARD_OBP40S3
            if (key == 2 && pageMode != VALUES) {
#endif
                if (dataIntv == 1) {
                    dataIntv = 2;
                } else if (dataIntv == 2) {
                    dataIntv = 3;
                } else if (dataIntv == 3) {
                    dataIntv = 4;
                } else {
                    dataIntv = 1;
                }
                return 0; // Commit the key
            }
        }

        // Keylock function
        if (key == 11) { // Code for keylock
            commonData->keylock = !commonData->keylock;
            return 0; // Commit the key
        }
        return key;
    }

    virtual void displayNew(PageData& pageData)
    {
#ifdef BOARD_OBP60S3
        // Clear optical warning
        if (flashLED == "Limit Violation") {
            setBlinkingLED(false);
            setFlashLED(false);
        }
#endif
        // buffer initialization will fail, if page is default page, because <displayNew> is not executed at system start for default page
        for (int i = 0; i < NUMVALUES; i++) {
            if (!dataChart[i]) { // Create chart objects if they don't exist

                GwApi::BoatValue* bValue = pageData.values[i]; // Page boat data element
                String bValName = bValue->getName(); // Value name
                String bValFormat = bValue->getFormat(); // Value format

                dataHstryBuf[i] = pageData.hstryBuffers->getBuffer(bValName);

                if (dataHstryBuf[i]) {
                    dataChart[i].reset(new Chart(*dataHstryBuf[i], *commonData, useSimuData));
                    LOG_DEBUG(GwLog::DEBUG, "PageTwoBigValues: Created chart object %d for %s", i, bValName.c_str());
                } else {
                    LOG_DEBUG(GwLog::DEBUG, "PageTwoBigValues: No chart object available for %s", bValName.c_str());
                }
            }
        }

        setupKeys(); // Adjust key definition depending on <pageMode> and chart-supported boat data type
    }

    int displayPage(PageData& pageData)
    {
        LOG_DEBUG(GwLog::LOG, "Display PageTwoBigValues");

        // Get boat values for page
        std::vector<GwApi::BoatValue*> bValue;
        bValue.push_back(pageData.values[0]); // Page boat data element 1
        bValue.push_back(pageData.values[1]); // Page boat data element 2

#ifdef BOARD_OBP60S3
        // Optical warning by limit violation (unused)
        if (String(flashLED) == "Limit Violation") {
            setBlinkingLED(false);
            setFlashLED(false);
        }
#endif
        if (bValue[0] == NULL && bValue[1] == NULL)
            return PAGE_OK; // no data, no page to display

        LOG_DEBUG(GwLog::DEBUG, "PageTwoBigValues: printing #1: %s, %.3f, #2: %s, %.3f",
            bValue[0]->getName().c_str(), bValue[0]->value, bValue[1]->getName().c_str(), bValue[1]->value);

        // Draw page
        //***********************************************************

        displaySetPartialWindow(0, 0, width, height); // Set partial update

        for (int i = 0; i < NUMVALUES; i++) {
            if (dataChart[i]) { // Check only if dataChart object exists at all
                if (!dataChart[i]->isValid()) {
                    dataChart[i]->init(); // try late initialization if chart object could not be properly initialized earlier due to missing boat data
                }
            }
        }

        if (pageMode == VALUES || (dataChart[0] == nullptr && dataChart[1] == nullptr)) {
            // show only data value; ignore other pageMode options if no chart supported boat data history buffer is available
            showData(bValue, FULL);

        } else if (pageMode == VAL1_CHART) { // show data value 1 and chart
            showData({ bValue[0] }, HALF);
            if (dataChart[0]) {
                dataChart[0]->showChrt(Chart::HORIZONTAL, Chart::HALF_SIZE_RIGHT_BOTTOM, dataIntv, Chart::NO_PRNT_NAME, Chart::NO_PRNT_VALUE, *bValue[0]);
            }

        } else if (pageMode == VAL2_CHART) { // show data value 2 and chart
            showData({ bValue[1] }, HALF);
            if (dataChart[1]) {
                dataChart[1]->showChrt(Chart::HORIZONTAL, Chart::HALF_SIZE_RIGHT_BOTTOM, dataIntv, Chart::NO_PRNT_NAME, Chart::NO_PRNT_VALUE, *bValue[1]);
            }

        } else if (pageMode == CHARTS) { // show both data charts
            if (dataChart[0]) {
                if (dataChart[1]) {
                    dataChart[0]->showChrt(Chart::HORIZONTAL, Chart::HALF_SIZE_LEFT_TOP, dataIntv, Chart::PRNT_NAME, Chart::PRNT_VALUE, *bValue[0]);
                } else {
                    dataChart[0]->showChrt(Chart::HORIZONTAL, Chart::FULL_SIZE, dataIntv, Chart::PRNT_NAME, Chart::PRNT_VALUE, *bValue[0]);
                }
            }
            if (dataChart[1]) {
                if (dataChart[0]) {
                    dataChart[1]->showChrt(Chart::HORIZONTAL, Chart::HALF_SIZE_RIGHT_BOTTOM, dataIntv, Chart::PRNT_NAME, Chart::PRNT_VALUE, *bValue[1]);
                } else {
                    dataChart[1]->showChrt(Chart::HORIZONTAL, Chart::FULL_SIZE, dataIntv, Chart::PRNT_NAME, Chart::PRNT_VALUE, *bValue[1]);
                }
            }
        }

        return PAGE_UPDATE;
    };
};

static Page* createPage(CommonData& common)
{
    return new PageTwoBigValues(common);
}

/**
 * with the code below we make this page known to the PageTask
 * we give it a type (name) that can be selected in the config
 * we define which function is to be called
 * and we provide the number of user parameters we expect
 * this will be number of BoatValue pointers in pageData.values
 */
PageDescription registerPageTwoBigValues(
    "TwoBigValues", // Page name
    createPage, // Action
    2, // Number of bus values depends on selection in Web configuration
    true // Show display header on/off
);

#endif
