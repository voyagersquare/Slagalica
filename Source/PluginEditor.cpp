#include "PluginEditor.h"

//==============================================================================
MainView::MainView (SlagalicaProcessor& p)
    : processor (p), dragButton (p), dragWavButton (p, true), waveform (p), pianoRoll (p)
{
    setWantsKeyboardFocus (true);

    // Header
    setupButton (loadButton, "LOAD", "Ucitaj audio datoteku (ili je povuci na plugin)");
    loadButton.onClick = [this] { openLoadDialog(); };

    setupButton (previewButton, "> PREVIEW", "Preslusaj pattern (Space). Kad DAW svira, prati njegov tempo i poziciju.");
    previewButton.setClickingTogglesState (true);
    previewButton.onClick = [this] { processor.setPreviewing (previewButton.getToggleState()); };

    setupButton (syncButton, "SYNC", "Sinkronizacija s DAW-om: Play u DAW-u pokrene preview, Stop ga zaustavi. "
                                     "Ako na traci svira MIDI clip, preview se sam ugasi da se pattern ne cuje dvaput.");
    syncButton.setClickingTogglesState (true);
    syncAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "hostSync", syncButton);

    setupButton (saveMidiButton, "SAVE MIDI", "Spremi pattern kao .mid datoteku");
    saveMidiButton.onClick = [this] { openSaveMidiDialog(); };

    fileLabel.setFont (SlagalicaLookAndFeel::monoFont (17.0f, true));
    fileLabel.setColour (juce::Label::textColourId, Colours::cyan);
    infoLabel.setFont (SlagalicaLookAndFeel::monoFont (12.0f));
    infoLabel.setColour (juce::Label::textColourId, Colours::text.withAlpha (0.6f));
    addAndMakeVisible (fileLabel);
    addAndMakeVisible (infoLabel);
    addAndMakeVisible (dragButton);
    addAndMakeVisible (dragWavButton);
    dragButton.onRightClick = [this] { openSaveMidiDialog(); };
    dragWavButton.onRightClick = [this] { openSaveWavDialog(); };

    addAndMakeVisible (waveform);

    // Chop
    setupChoice (stretchMode, "stretchMode", "MODE",
                 "Beats: za bubnjeve (udarci ostaju netaknuti, rastezu se repovi). "
                 "Tonal: za melodije (fazni vokoder, cuva visinu tona). Re-Pitch: kao vinil, mijenja i visinu.");
    setupChoice (stretchBars, "stretchBars", "LENGTH", "Na koliko taktova (u tempu DAW-a) se rasteze cijeli sample. Auto = najblizi.");
    stretchMode.label.setVisible (false);
    stretchBars.label.setVisible (false);

    stretchTitle.setText ("TIME STRETCH", juce::dontSendNotification);
    stretchTitle.setFont (SlagalicaLookAndFeel::titleFont (12.0f));
    stretchTitle.setColour (juce::Label::textColourId, Colours::yellow);
    addAndMakeVisible (stretchTitle);

    stretchInfo.setFont (SlagalicaLookAndFeel::monoFont (12.0f));
    stretchInfo.setColour (juce::Label::textColourId, Colours::text.withAlpha (0.7f));
    addAndMakeVisible (stretchInfo);

    setupChoice (chopMode, "chopMode", "CHOP MODE", "Equal: jednaki dijelovi. Lazy: rucni markeri / TAP. Transient: rezanje na udarcima.");
    setupChoice (slices, "slices", "SLICES", "Broj jednakih dijelova (Equal)");
    setupKnob (sensitivity, "sensitivity", "SENS", "Osjetljivost detekcije transijenata", Colours::yellow);

    for (auto* b : { &playSampleButton, &tapButton, &clearButton })
    {
        b->setColour (juce::TextButton::buttonColourId, Colours::yellow);
        b->setColour (juce::TextButton::buttonOnColourId, Colours::yellow);
    }
    setupButton (playSampleButton, "PLAY", "Sviraj cijeli sample (P)");
    playSampleButton.setClickingTogglesState (true);
    playSampleButton.onClick = [this] { togglePlaySample(); };

    setupButton (tapButton, "TAP", "Lazy chop: dok sample svira, pritisni TAP (ili tipku T) da postavis marker");
    tapButton.onClick = [this] { processor.lazyTap(); };

    setupButton (clearButton, "CLEAR", "Isprazni piano roll. Equal zadrzava broj sliceova, Lazy i Transient se vracaju na 8 jednakih dijelova.");
    clearButton.onClick = [this] { processor.clearPatternAndSlices(); };

    // Pattern
    setupChoice (bars, "bars", "BARS", "Duljina patterna u taktovima (4/4)");
    setupChoice (grid, "grid", "GRID", "Kvantizacija: razmak izmedu nota");
    setupKnob (density, "density", "DENSITY", "Koliko koraka mreze dobije notu");
    setupKnob (repeat, "repeat", "REPEAT", "Sansa da nota ponovi prethodni slice");
    setupKnob (pitchChance, "pitchChance", "PITCH %", "Sansa da nota dobije promjenu pitcha");
    setupKnob (pitchRange, "pitchRange", "RANGE", "Najveca promjena pitcha u polutonovima (+/-)");
    setupKnob (gate, "gate", "GATE", "Duljina nota u odnosu na razmak do sljedece note");
    setupKnob (swing, "swing", "SWING", "Pomice svaki drugi korak mreze kasnije (100% = triola)");
    setupKnob (humanize, "humanize", "HUMAN", "Nasumicna jacina (velocity) novih nota");
    setupKnob (ratchet, "ratchet", "RATCHET", "Sansa da nota postane brzi roll od 2-4 udarca");
    setupKnob (reverse, "reverse", "REVERSE", "Sansa da nota svira slice unatrag");
    setupKnob (probability, "probability", "PROB", "Koliki dio nota svira samo ponekad (30-80 % sanse svaki put). Pattern tako zivi u loopu.");
    setupKnob (offset, "offset", "OFFSET", "Sansa da nota krene od nasumicnog mjesta unutar slicea");
    setupKnob (stutter, "stutter", "STUTTER", "Sansa za stutter: kratki dio pocetka slicea se brzo ponavlja (1/32, 1/64, 1/128)");
    setupChoice (scale, "scale", "SCALE", "Ljestvica za PITCH: promjene pitcha ostaju u ljestvici (u odnosu na ton samplea)");
    setupChoice (sampleKey, "sampleKey", "SAMPLE KEY", "Tonalitet samplea (osnovni ton). AUTO ga prepozna iz zvuka.");
    setupChoice (songKey, "songKey", "SONG KEY", "Tonalitet pjesme. Sample se transponira iz SAMPLE KEY u SONG KEY, a SCALE vrijedi za SONG KEY.");
    setupButton (keyAutoButton, "AUTO", "Prepoznaj tonalitet samplea iz zvuka (za melodijske sample)");
    keyAutoButton.onClick = [this]
    {
        const auto key = processor.detectSampleKey();
        if (! key.valid)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Slagalica", "Nema samplea ili u njemu nema tonova.");
        updateKeyLabels();
    };
    setupChoice (cycle, "cycle", "POLY", "Polimetrija: figura od N koraka se ponavlja preko taktova (npr. 3 ili 5 preko 4/4)");

    // Pattern toolbar
    setupButton (randomizeButton, "RANDOMIZE", "Slozi novi nasumicni pattern (R). Zakljucani koraci ostaju.");
    randomizeButton.setColour (juce::TextButton::buttonColourId, Colours::tab);
    randomizeButton.onClick = [this] { processor.randomize(); };

    setupButton (variateButton, "VARIATION", "Promijeni samo dio patterna (V). Koliko - odredjuje AMOUNT.");
    variateButton.setColour (juce::TextButton::buttonColourId, Colours::magenta);
    variateButton.onClick = [this] { processor.variate(); };

    variationAmount.setTooltip ("Koliki dio patterna VARIATION mijenja");
    variationAmount.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    variationAmount.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 100, 24);
    addAndMakeVisible (variationAmount);
    variationAttachment = std::make_unique<SliderAttachment> (processor.apvts, "variation", variationAmount);
    variationAmount.textFromValueFunction = [] (double v) { return "AMOUNT " + juce::String (juce::roundToInt (v)) + " %"; };
    variationAmount.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue(); };
    variationAmount.updateText();

    setupButton (undoButton, "<", "Prethodni pattern (Ctrl+Z)");
    undoButton.onClick = [this] { processor.historyBack(); };
    setupButton (redoButton, ">", "Sljedeci pattern (Ctrl+Y)");
    redoButton.onClick = [this] { processor.historyForward(); };

    historyLabel.setFont (SlagalicaLookAndFeel::monoFont (14.0f, true));
    historyLabel.setJustificationType (juce::Justification::centred);
    historyLabel.setColour (juce::Label::textColourId, Colours::cyan);
    addAndMakeVisible (historyLabel);

    setupButton (songButton, "SONG", "Song mode: PREVIEW, DRAG MIDI i DRAG WAV koriste lanac memorija (npr. AABA) umjesto trenutnog patterna");
    songButton.setClickingTogglesState (true);
    songButton.setColour (juce::TextButton::buttonColourId, Colours::violet);
    songButton.setColour (juce::TextButton::buttonOnColourId, Colours::violet);
    songButton.onClick = [this] { processor.setSongMode (songButton.getToggleState()); };

    songChain.setTooltip ("Redoslijed memorija za song mode, npr. AABA ili ABACABAD (do 32 slova)");
    songChain.setFont (SlagalicaLookAndFeel::monoFont (15.0f, true));
    songChain.setJustification (juce::Justification::centred);
    songChain.setInputRestrictions (32, "ABCDEFGHabcdefgh");
    songChain.setColour (juce::TextEditor::backgroundColourId, Colours::display);
    songChain.setColour (juce::TextEditor::textColourId, Colours::cyan);
    songChain.setColour (juce::TextEditor::outlineColourId, Colours::violet.withAlpha (0.6f));
    songChain.setColour (juce::TextEditor::focusedOutlineColourId, Colours::violet);
    songChain.setText (processor.getSongChain(), false);
    songChain.onTextChange = [this] { processor.setSongChain (songChain.getText()); };
    songChain.onReturnKey = [this] { grabKeyboardFocus(); };
    addAndMakeVisible (songChain);

    songLabel.setFont (SlagalicaLookAndFeel::monoFont (12.0f, true));
    songLabel.setColour (juce::Label::textColourId, Colours::violet);
    addAndMakeVisible (songLabel);

    memoryLabel.setText ("MEMORY", juce::dontSendNotification);
    memoryLabel.setFont (SlagalicaLookAndFeel::titleFont (11.0f));
    memoryLabel.setJustificationType (juce::Justification::centredRight);
    memoryLabel.setColour (juce::Label::textColourId, Colours::yellow);
    addAndMakeVisible (memoryLabel);

    for (int i = 0; i < SlagalicaProcessor::numSlots; ++i)
    {
        auto& b = slotButtons[(size_t) i];
        setupButton (b, juce::String::charToString ((juce::juce_wchar) ('A' + i)),
                     "Klik: spremi pattern u prazno mjesto / ucitaj spremljeni. Shift+klik: prepisi. Desni klik: izbornik.");
        b.onClick = [this, i]
        {
            if (! processor.isSlotFilled (i) || juce::ModifierKeys::currentModifiers.isShiftDown())
                processor.storeSlot (i);
            else
                processor.recallSlot (i);
        };
        b.onRightClick = [this, i] { showSlotMenu (i); };
        b.setColour (juce::TextButton::buttonColourId, Colours::violet);
        b.setColour (juce::TextButton::buttonOnColourId, Colours::violet);
    }

    setupButton (unlockButton, "UNLOCK", "Otkljucaj sve korake. Korak zakljucas klikom na traku s brojevima taktova.");
    unlockButton.onClick = [this] { processor.clearLocks(); };

    // Sampler
    setupKnob (volume, "volume", "VOLUME", "Glasnoca", Colours::magenta);
    setupKnob (attack, "attack", "ATTACK", "Attack svakog slicea", Colours::magenta);
    setupKnob (release, "release", "RELEASE", "Release nakon note-off", Colours::magenta);
    setupKnob (bendRange, "bendRange", "BEND", "Pitch bend range u polutonovima. Pattern salje pitch preko pitch benda.", Colours::magenta);
    setupKnob (rootNote, "rootNote", "ROOT", "Nota prvog slicea; ostali slijede kromatski prema gore", Colours::magenta);

    monoButton.setColour (juce::TextButton::buttonColourId, Colours::magenta);
    monoButton.setColour (juce::TextButton::buttonOnColourId, Colours::magenta);
    oneShotButton.setColour (juce::TextButton::buttonColourId, Colours::magenta);
    oneShotButton.setColour (juce::TextButton::buttonOnColourId, Colours::magenta);
    thruButton.setColour (juce::TextButton::buttonColourId, Colours::magenta);
    thruButton.setColour (juce::TextButton::buttonOnColourId, Colours::magenta);
    setupButton (monoButton, "MONO", "Ukljuceno: svaka nova nota odmah prekida prethodni slice (jedan glas, klasicno za breakove). "
                                     "Iskljuceno: slice-ovi se preklapaju. Razlika se cuje kad se zvukovi preklapaju (THRU, 1-SHOT, dugi release).");
    monoButton.setClickingTogglesState (true);
    monoAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "mono", monoButton);

    setupButton (oneShotButton, "1-SHOT", "Ukljuceno: duljina note se ignorira, zvuk svira do kraja (do markera, ili s THRU do kraja samplea). "
                                          "Iskljuceno: zvuk traje koliko i nota.");
    oneShotButton.setClickingTogglesState (true);
    oneShotAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "oneShot", oneShotButton);

    setupButton (thruButton, "THRU", "Playthrough. Ukljuceno: duga nota nastavlja svirati preko markera u sljedece slice-ove. "
                                     "Iskljuceno: svaki slice staje na svom markeru.");
    thruButton.setClickingTogglesState (true);
    thruAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "playThru", thruButton);

    // Piano roll
    rollViewport.setViewedComponent (&pianoRoll, false);
    rollViewport.setScrollBarsShown (true, true);
    pianoRoll.setViewport (&rollViewport);
    addAndMakeVisible (rollViewport);

    addAndMakeVisible (scanlines);   // last, so it is drawn over everything

    processor.addChangeListener (this);
    refreshAll();
    startTimerHz (30);
}

MainView::~MainView()
{
    processor.removeChangeListener (this);
}

void MainView::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text, const juce::String& tooltip,
                          juce::Colour neon)
{
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, neon);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    k.slider.setTooltip (tooltip);
    k.slider.setMouseDragSensitivity (180);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setFont (SlagalicaLookAndFeel::titleFont (11.0f));
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, Colours::text.withAlpha (0.75f));
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<SliderAttachment> (processor.apvts, paramId, k.slider);
}

void MainView::setupChoice (Choice& c, const juce::String& paramId, const juce::String& text, const juce::String& tooltip)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (paramId)))
        c.box.addItemList (param->choices, 1);

    c.box.setTooltip (tooltip);
    c.box.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (c.box);

    c.label.setText (text, juce::dontSendNotification);
    c.label.setFont (SlagalicaLookAndFeel::titleFont (11.0f));
    c.label.setColour (juce::Label::textColourId, Colours::text.withAlpha (0.75f));
    addAndMakeVisible (c.label);

    c.attachment = std::make_unique<ComboAttachment> (processor.apvts, paramId, c.box);
}

void MainView::setupButton (juce::TextButton& b, const juce::String& text, const juce::String& tooltip)
{
    b.setButtonText (text);
    b.setTooltip (tooltip);
    b.setWantsKeyboardFocus (false);
    addAndMakeVisible (b);
}

void MainView::placeKnob (Knob& k, juce::Rectangle<int> area)
{
    k.label.setBounds (area.removeFromTop (16));
    k.slider.setBounds (area);
}

void MainView::placeChoice (Choice& c, juce::Rectangle<int> area)
{
    c.label.setBounds (area.removeFromTop (18));
    c.box.setBounds (area.removeFromTop (26));
}

//==============================================================================
void MainView::paint (juce::Graphics& g)
{
    using LF = SlagalicaLookAndFeel;
    LF::drawBackdrop (g, getLocalBounds());

    // Header strip with a neon underline.
    {
        auto strip = headerArea.toFloat().expanded (12.0f, 6.0f).withY (0.0f);
        g.setColour (Colours::background.withAlpha (0.6f));
        g.fillRect (strip.withBottom (headerArea.getBottom() + 4.0f));

        juce::Path underline;
        underline.startNewSubPath (0.0f, (float) headerArea.getBottom() + 4.0f);
        underline.lineTo ((float) getWidth(), (float) headerArea.getBottom() + 4.0f);
        juce::ColourGradient grad (Colours::cyan, 0.0f, 0.0f, Colours::magenta, (float) getWidth(), 0.0f, false);
        g.setGradientFill (grad);
        g.setOpacity (0.25f);
        g.strokePath (underline, juce::PathStrokeType (5.0f));
        g.setGradientFill (grad);
        g.strokePath (underline, juce::PathStrokeType (1.2f));
    }

    // Glitch logo: magenta and cyan copies offset behind the white title.
    {
        auto logo = headerArea.withWidth (230).toFloat();
        auto titleArea = logo.removeFromTop (34.0f);
        const auto font = LF::titleFont (30.0f);
        g.setFont (font);

        g.setColour (Colours::magenta.withAlpha (0.8f));
        g.drawText ("SLAGALICA", titleArea.translated (-2.0f, 1.0f), juce::Justification::centredLeft, false);
        g.setColour (Colours::cyan.withAlpha (0.8f));
        g.drawText ("SLAGALICA", titleArea.translated (2.0f, -1.0f), juce::Justification::centredLeft, false);
        LF::drawGlowText (g, "SLAGALICA", titleArea, juce::Justification::centredLeft, font, juce::Colours::white);

        // A glitch slice through the title.
        g.setColour (Colours::cyan.withAlpha (0.55f));
        g.fillRect (titleArea.getX() + 60.0f, titleArea.getY() + 19.0f, 70.0f, 2.0f);
        g.setColour (Colours::magenta.withAlpha (0.55f));
        g.fillRect (titleArea.getX() + 130.0f, titleArea.getY() + 9.0f, 40.0f, 1.5f);

        g.setColour (Colours::yellow);
        g.setFont (LF::monoFont (11.0f, true));
        g.drawText ("CHOP // RANDOMIZE // DRAG", logo, juce::Justification::centredLeft, false);
    }

    LF::drawPanel (g, samplePanel, "SAMPLE", Colours::cyan);
    LF::drawPanel (g, chopPanel, "CHOP", Colours::yellow);
    LF::drawPanel (g, patternPanel, "PATTERN", Colours::cyan);
    LF::drawPanel (g, samplerPanel, "SAMPLER", Colours::magenta);
    LF::drawPanel (g, rollPanel, "PIANO ROLL", Colours::violet);

    g.setColour (Colours::text.withAlpha (0.45f));
    g.setFont (LF::monoFont (10.5f));
    g.drawText ("klik = sviraj slice   dvoklik = novi marker   povuci marker = pomakni   desni klik = obrisi",
                samplePanel.withHeight (18).withTrimmedLeft (130).withTrimmedRight (40), juce::Justification::centredRight);
    g.drawText ("klik = nota   rub note = duljina   kotacic = zoom   shift+kotacic = vert. zoom   ctrl+kotacic = pitch   klik na takt = lock",
                rollPanel.withHeight (18).withTrimmedLeft (150).withTrimmedRight (40), juce::Justification::centredRight);

    g.setColour (Colours::magenta.withAlpha (0.55f));
    g.drawFittedText ("desni klik na slice u waveformu\n= gain / pitch / reverse / ADSR slicea",
                      sliceHintArea, juce::Justification::centredLeft, 2);
}

void MainView::resized()
{
    auto area = getLocalBounds().reduced (12);

    headerArea = area.removeFromTop (48);
    {
        auto h = headerArea;
        h.removeFromLeft (220);
        loadButton.setBounds (h.removeFromLeft (90).reduced (0, 7));
        h.removeFromLeft (14);

        auto right = h.removeFromRight (658);
        dragWavButton.setBounds (right.removeFromRight (155).reduced (0, 4));
        right.removeFromRight (6);
        dragButton.setBounds (right.removeFromRight (165).reduced (0, 4));
        right.removeFromRight (10);
        saveMidiButton.setBounds (right.removeFromRight (110).reduced (0, 7));
        right.removeFromRight (10);
        previewButton.setBounds (right.removeFromRight (120).reduced (0, 7));
        right.removeFromRight (6);
        syncButton.setBounds (right.removeFromRight (62).reduced (0, 7));

        fileLabel.setBounds (h.removeFromTop (h.getHeight() / 2 + 2));
        infoLabel.setBounds (h);
    }

    area.removeFromTop (8);
    samplePanel = area.removeFromTop (246);
    {
        auto inner = samplePanel.reduced (12).withTrimmedTop (14);
        stretchRow = inner.removeFromBottom (28);
        inner.removeFromBottom (6);
        waveform.setBounds (inner);

        auto r = stretchRow;
        stretchTitle.setBounds (r.removeFromLeft (118));
        stretchMode.box.setBounds (r.removeFromLeft (170).reduced (0, 1));
        r.removeFromLeft (8);
        stretchBars.box.setBounds (r.removeFromLeft (110).reduced (0, 1));
        r.removeFromLeft (16);
        stretchInfo.setBounds (r);
    }

    area.removeFromTop (8);
    auto controls = area.removeFromTop (236);
    chopPanel = controls.removeFromLeft (310);
    controls.removeFromLeft (8);
    samplerPanel = controls.removeFromRight (370);
    controls.removeFromRight (8);
    patternPanel = controls;

    {
        auto inner = chopPanel.reduced (12).withTrimmedTop (16);
        auto col1 = inner.removeFromLeft (104);
        col1.removeFromTop (20);
        placeChoice (chopMode, col1.removeFromTop (52));
        col1.removeFromTop (30);
        placeChoice (slices, col1.removeFromTop (52));

        inner.removeFromLeft (6);
        placeKnob (sensitivity, inner.removeFromLeft (76).withSizeKeepingCentre (76, 96));

        inner.removeFromLeft (10);
        inner = inner.reduced (0, 16);
        const int bh = 34, gap = (inner.getHeight() - 3 * bh) / 2;
        playSampleButton.setBounds (inner.removeFromTop (bh));
        inner.removeFromTop (gap);
        tapButton.setBounds (inner.removeFromTop (bh));
        inner.removeFromTop (gap);
        clearButton.setBounds (inner.removeFromTop (bh));
    }

    {
        auto inner = patternPanel.reduced (12).withTrimmedTop (16);
        auto col1 = inner.removeFromLeft (76);
        placeChoice (bars, col1.removeFromTop (52));
        col1.removeFromTop (14);
        placeChoice (grid, col1.removeFromTop (52));
        col1.removeFromTop (14);
        placeChoice (cycle, col1.removeFromTop (52));

        inner.removeFromLeft (8);
        auto col2 = inner.removeFromLeft (126);
        placeChoice (scale, col2.removeFromTop (52));
        col2.removeFromTop (14);
        {
            auto row = col2.removeFromTop (52);
            sampleKey.label.setBounds (row.removeFromTop (18));
            auto boxRow = row.removeFromTop (26);
            keyAutoButton.setBounds (boxRow.removeFromRight (58));
            boxRow.removeFromRight (4);
            sampleKey.box.setBounds (boxRow);
        }
        col2.removeFromTop (14);
        placeChoice (songKey, col2.removeFromTop (52));

        inner.removeFromLeft (4);
        auto row1 = inner.removeFromTop (inner.getHeight() / 2);
        auto row2 = inner;
        const int w = row1.getWidth() / 6;
        for (auto* k : { &density, &repeat, &pitchChance, &pitchRange, &gate, &swing })
            placeKnob (*k, row1.removeFromLeft (w).withSizeKeepingCentre (w, 96));
        for (auto* k : { &humanize, &ratchet, &reverse, &probability, &offset, &stutter })
            placeKnob (*k, row2.removeFromLeft (w).withSizeKeepingCentre (w, 96));
    }

    {
        auto inner = samplerPanel.reduced (12).withTrimmedTop (16);
        auto toggles = inner.removeFromRight (74).reduced (0, 12);
        const int gap = (toggles.getHeight() - 3 * 32) / 2;
        monoButton.setBounds (toggles.removeFromTop (32));
        toggles.removeFromTop (gap);
        oneShotButton.setBounds (toggles.removeFromTop (32));
        toggles.removeFromTop (gap);
        thruButton.setBounds (toggles.removeFromTop (32));

        inner.removeFromRight (6);
        const int w = inner.getWidth() / 5;
        for (auto* k : { &volume, &attack, &release, &bendRange, &rootNote })
            placeKnob (*k, inner.removeFromLeft (w).withSizeKeepingCentre (w, 96));

        // Hint for the per-slice settings below the knobs.
        sliceHintArea = samplerPanel.reduced (16).removeFromBottom (36).withTrimmedRight (80);
    }

    area.removeFromTop (8);
    rollPanel = area;
    auto rollInner = rollPanel.reduced (12).withTrimmedTop (14);

    toolbarArea = rollInner.removeFromTop (34);
    {
        auto t = toolbarArea;
        randomizeButton.setBounds (t.removeFromLeft (150));
        t.removeFromLeft (8);
        variateButton.setBounds (t.removeFromLeft (120));
        t.removeFromLeft (6);
        variationAmount.setBounds (t.removeFromLeft (130).reduced (0, 4));

        t.removeFromLeft (30);
        undoButton.setBounds (t.removeFromLeft (34));
        historyLabel.setBounds (t.removeFromLeft (70));
        redoButton.setBounds (t.removeFromLeft (34));

        t.removeFromLeft (16);
        songButton.setBounds (t.removeFromLeft (66));
        t.removeFromLeft (4);
        songChain.setBounds (t.removeFromLeft (96).reduced (0, 3));
        t.removeFromLeft (4);
        songLabel.setBounds (t.removeFromLeft (46));

        unlockButton.setBounds (t.removeFromRight (100));
        t.removeFromRight (24);
        for (int i = SlagalicaProcessor::numSlots - 1; i >= 0; --i)
        {
            slotButtons[(size_t) i].setBounds (t.removeFromRight (34));
            t.removeFromRight (4);
        }
        memoryLabel.setBounds (t.removeFromRight (70));
    }

    rollInner.removeFromTop (6);
    rollViewport.setBounds (rollInner);
    scanlines.setBounds (getLocalBounds());

    pianoRoll.updateLayout();
}

//==============================================================================
void MainView::updateKeyLabels()
{
    const auto detected = processor.getLastDetectedKey();
    const auto sampleText = detected.valid ? "SAMPLE KEY " + KeyDetect::keyNames()[detected.tonic] + (detected.minor ? "m" : "")
                                           : juce::String ("SAMPLE KEY");
    const int t = processor.getKeyTranspose();
    const auto songText = t == 0 ? juce::String ("SONG KEY") : "SONG KEY " + juce::String (t > 0 ? "+" : "") + juce::String (t) + " st";

    if (sampleKey.label.getText() != sampleText)
        sampleKey.label.setText (sampleText, juce::dontSendNotification);
    if (songKey.label.getText() != songText)
    {
        songKey.label.setText (songText, juce::dontSendNotification);
        songKey.label.setColour (juce::Label::textColourId, t == 0 ? Colours::text.withAlpha (0.75f) : Colours::magenta);
    }
}

//==============================================================================
void MainView::updateStretchInfo()
{
    const auto info = processor.getStretchInfo();
    const bool hasSample = processor.getCurrent()->sample != nullptr;
    const bool on = info.mode != TimeStretch::off;

    stretchBars.box.setEnabled (on);

    juce::String text;
    auto colour = Colours::text.withAlpha (0.7f);

    if (! hasSample)
        text = "-";
    else if (! on)
        text = "OFF // sample svira u originalnom tempu";
    else if (info.busy)
    {
        text = "PROCESSING...";
        colour = Colours::yellow;
    }
    else
    {
        text = juce::String (info.bars) + (info.bars == 1 ? " BAR" : " BARS") + " // "
             + juce::String (info.sourceBpm, 1) + " BPM -> " + juce::String (info.targetBpm, 1) + " BPM // x"
             + juce::String (info.ratio, 2);

        if (info.mode != TimeStretch::repitch && (info.ratio < 0.75 || info.ratio > 1.5))
        {
            text += "  (jako rastezanje - probaj drugi broj taktova)";
            colour = Colours::magenta;
        }
        else
            colour = Colours::cyan;
    }

    if (text != lastStretchText)
    {
        lastStretchText = text;
        stretchInfo.setText (text, juce::dontSendNotification);
        stretchInfo.setColour (juce::Label::textColourId, colour);
    }
}

//==============================================================================
void MainView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshAll();
}

void MainView::refreshAll()
{
    const auto snap = processor.getCurrent();

    if (snap->sample != nullptr)
    {
        fileLabel.setText ("> " + snap->sample->name.toUpperCase(), juce::dontSendNotification);
        infoLabel.setText (juce::String (snap->sample->sampleRate, 0) + "HZ // "
                               + juce::String (snap->sample->getLengthSeconds(), 2) + "S // "
                               + (snap->sample->original != nullptr ? "STRETCH x" + juce::String (snap->sample->stretchRatio, 2) + " // " : juce::String())
                               + juce::String (snap->numSlices()) + " SLICES "
                               + SlagalicaProcessor::noteName (processor.getRootNote()) + "-"
                               + SlagalicaProcessor::noteName (processor.getRootNote() + juce::jmax (0, snap->numSlices() - 1)) + " // "
                               + juce::String (snap->pattern.notes.size()) + " NOTES",
                           juce::dontSendNotification);
    }
    else
    {
        fileLabel.setText ("> NO SIGNAL_", juce::dontSendNotification);
        infoLabel.setText ("Ucitaj WAV / AIFF / FLAC / MP3 / OGG", juce::dontSendNotification);
    }

    const int mode = processor.getChopMode();
    slices.box.setEnabled (mode == SlagalicaProcessor::chopEqual);
    sensitivity.slider.setEnabled (mode == SlagalicaProcessor::chopTransient);
    previewButton.setToggleState (processor.isPreviewing(), juce::dontSendNotification);

    const bool hasSlices = snap->numSlices() > 0;
    randomizeButton.setEnabled (hasSlices);
    variateButton.setEnabled (hasSlices && ! snap->pattern.notes.empty());
    undoButton.setEnabled (processor.canGoBack());
    redoButton.setEnabled (processor.canGoForward());
    historyLabel.setText (processor.getHistorySize() > 0
                              ? juce::String (processor.getHistoryIndex() + 1) + " / " + juce::String (processor.getHistorySize())
                              : juce::String ("-"),
                          juce::dontSendNotification);

    for (int i = 0; i < SlagalicaProcessor::numSlots; ++i)
        slotButtons[(size_t) i].setToggleState (processor.isSlotFilled (i), juce::dontSendNotification);

    const int locks = processor.getNumLockedSteps();
    unlockButton.setButtonText (locks > 0 ? "UNLOCK (" + juce::String (locks) + ")" : "UNLOCK");
    unlockButton.setEnabled (locks > 0);

    updateStretchInfo();
    updateKeyLabels();
    waveform.refresh();
    pianoRoll.refresh();
    resized();   // the piano roll height depends on the number of slices
    repaint (headerArea);
    dragButton.repaint();
    dragWavButton.repaint();

    songButton.setToggleState (processor.isSongMode(), juce::dontSendNotification);
    if (! songChain.hasKeyboardFocus (false) && songChain.getText() != processor.getSongChain())
        songChain.setText (processor.getSongChain(), false);
}

void MainView::timerCallback()
{
    if (! focusGrabbed && isShowing())
    {
        focusGrabbed = true;
        grabKeyboardFocus();
    }

    waveform.updatePlayhead();
    pianoRoll.updatePlayhead();
    updateStretchInfo();
    updateKeyLabels();

    {
        const auto pos = processor.getSongPosition();
        const auto text = pos.isNotEmpty() ? pos : (processor.isSongMode() ? juce::String ("ON") : juce::String());
        if (songLabel.getText() != text)
            songLabel.setText (text, juce::dontSendNotification);
    }

    if (playingSample && processor.getPlayheadSample() < 0.0)
    {
        playingSample = false;
        playSampleButton.setToggleState (false, juce::dontSendNotification);
    }

    if (previewButton.getToggleState() != processor.isPreviewing())
        previewButton.setToggleState (processor.isPreviewing(), juce::dontSendNotification);
}

void MainView::togglePlaySample()
{
    if (playingSample)
    {
        processor.stopAudition();
        playingSample = false;
    }
    else if (processor.getCurrent()->sample != nullptr)
    {
        processor.playWholeSample();
        playingSample = true;
    }

    playSampleButton.setToggleState (playingSample, juce::dontSendNotification);
}

void MainView::showSlotMenu (int slot)
{
    const auto name = juce::String::charToString ((juce::juce_wchar) ('A' + slot));
    const bool filled = processor.isSlotFilled (slot);

    juce::PopupMenu menu;
    menu.addSectionHeader ("Memorija " + name);
    menu.addItem (1, "Spremi trenutni pattern");
    menu.addItem (2, "Ucitaj", filled);
    menu.addItem (3, "Obrisi", filled);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slotButtons[(size_t) slot]),
                        [this, slot] (int r)
                        {
                            if (r == 1) processor.storeSlot (slot);
                            if (r == 2) processor.recallSlot (slot);
                            if (r == 3) processor.clearSlot (slot);
                        });
}

bool MainView::keyPressed (const juce::KeyPress& key)
{
    const auto c = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());

    if (c == 't')                     { processor.lazyTap(); return true; }
    if (c == 'p')                     { togglePlaySample(); return true; }
    if (key.getModifiers().isCommandDown())
    {
        if (c == 'z' && key.getModifiers().isShiftDown()) { processor.historyForward(); return true; }
        if (c == 'z')                                     { processor.historyBack(); return true; }
        if (c == 'y')                                     { processor.historyForward(); return true; }
        return false;
    }

    if (c == 'r')                     { processor.randomize(); return true; }
    if (c == 'v')                     { processor.variate(); return true; }
    if (key == juce::KeyPress::spaceKey)
    {
        processor.setPreviewing (! processor.isPreviewing());
        return true;
    }

    return false;
}

void MainView::mouseDown (const juce::MouseEvent&)
{
    grabKeyboardFocus();
}

//==============================================================================
bool MainView::isInterestedInFileDrag (const juce::StringArray& files)
{
    const auto wildcard = processor.getFormatManager().getWildcardForAllFormats();
    for (auto& f : files)
        if (juce::File (f).hasFileExtension (wildcard.removeCharacters ("*")))
            return true;
    return false;
}

void MainView::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty())
        loadFile (juce::File (files[0]));
}

void MainView::loadFile (const juce::File& file)
{
    juce::String error;
    if (! processor.loadFile (file, error))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Slagalica", error);

    playingSample = false;
    playSampleButton.setToggleState (false, juce::dontSendNotification);
    previewButton.setToggleState (false, juce::dontSendNotification);
}

void MainView::openLoadDialog()
{
    chooser = std::make_unique<juce::FileChooser> ("Ucitaj sample", juce::File(),
                                                   processor.getFormatManager().getWildcardForAllFormats());

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file.existsAsFile())
                                  loadFile (file);
                          });
}

void MainView::openSaveMidiDialog()
{
    const auto snap = processor.getCurrent();
    if (snap->playPattern().notes.empty())
        return;

    const juce::String name = (snap->sample != nullptr ? snap->sample->name : juce::String ("Slagalica")) + "_pattern.mid";
    chooser = std::make_unique<juce::FileChooser> ("Spremi MIDI",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name),
                                                   "*.mid");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File())
                                  return;

                              if (! file.hasFileExtension ("mid"))
                                  file = file.withFileExtension ("mid");

                              if (! processor.exportMidi (file))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Slagalica",
                                                                          "Ne mogu spremiti " + file.getFullPathName());
                          });
}

void MainView::openSaveWavDialog()
{
    const auto snap = processor.getCurrent();
    if (snap->numSlices() == 0 || snap->playPattern().notes.empty())
        return;

    const juce::String name = (snap->sample != nullptr ? snap->sample->name : juce::String ("Slagalica")) + "_pattern.wav";
    chooser = std::make_unique<juce::FileChooser> ("Spremi WAV",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name),
                                                   "*.wav");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (file == juce::File())
                                  return;

                              if (! file.hasFileExtension ("wav"))
                                  file = file.withFileExtension ("wav");

                              if (! processor.exportWav (file))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Slagalica",
                                                                          "Ne mogu spremiti " + file.getFullPathName());
                          });
}

//==============================================================================
SlagalicaEditor::SlagalicaEditor (SlagalicaProcessor& p)
    : AudioProcessorEditor (&p)
{
    setLookAndFeel (&lookAndFeel);
    view = std::make_unique<MainView> (p);
    addAndMakeVisible (*view);
    view->sendLookAndFeelChange();   // children were made before they had this look-and-feel

    const double ratio = (double) MainView::designWidth / MainView::designHeight;
    setResizable (true, true);
    setResizeLimits (MainView::designWidth * 6 / 10, MainView::designHeight * 6 / 10,
                     MainView::designWidth * 2, MainView::designHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (ratio);

    setSize (MainView::designWidth * 85 / 100, MainView::designHeight * 85 / 100);
}

SlagalicaEditor::~SlagalicaEditor()
{
    view.reset();
    setLookAndFeel (nullptr);
}

void SlagalicaEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainView::designWidth;
    if (view == nullptr)
        return;

    view->setBounds (0, 0, MainView::designWidth, MainView::designHeight);
    view->setTransform (juce::AffineTransform::scale (scale));
}
