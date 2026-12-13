#include "PluginEditor.h"

//==============================================================================
MainView::MainView (SlagalicaProcessor& p)
    : processor (p), dragButton (p), waveform (p), pianoRoll (p)
{
    setWantsKeyboardFocus (true);

    // Header
    setupButton (loadButton, "LOAD", "Ucitaj audio datoteku (ili je povuci na plugin)");
    loadButton.onClick = [this] { openLoadDialog(); };

    setupButton (previewButton, "PREVIEW", "Preslusaj pattern (Space). Kad DAW svira, prati njegov tempo i poziciju.");
    previewButton.setClickingTogglesState (true);
    previewButton.onClick = [this] { processor.setPreviewing (previewButton.getToggleState()); };

    setupButton (saveMidiButton, "SAVE MIDI", "Spremi pattern kao .mid datoteku");
    saveMidiButton.onClick = [this] { openSaveMidiDialog(); };

    fileLabel.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    fileLabel.setColour (juce::Label::textColourId, Colours::text);
    infoLabel.setFont (juce::FontOptions (12.5f));
    infoLabel.setColour (juce::Label::textColourId, Colours::textDim);
    addAndMakeVisible (fileLabel);
    addAndMakeVisible (infoLabel);
    addAndMakeVisible (dragButton);

    addAndMakeVisible (waveform);

    // Chop
    setupChoice (chopMode, "chopMode", "CHOP MODE", "Equal: jednaki dijelovi. Lazy: rucni markeri / TAP. Transient: rezanje na udarcima.");
    setupChoice (slices, "slices", "SLICES", "Broj jednakih dijelova (Equal)");
    setupKnob (sensitivity, "sensitivity", "SENS", "Osjetljivost detekcije transijenata");

    setupButton (playSampleButton, "PLAY", "Sviraj cijeli sample (P)");
    playSampleButton.setClickingTogglesState (true);
    playSampleButton.onClick = [this] { togglePlaySample(); };

    setupButton (tapButton, "TAP", "Lazy chop: dok sample svira, pritisni TAP (ili tipku T) da postavis marker");
    tapButton.onClick = [this] { processor.lazyTap(); };

    setupButton (clearButton, "CLEAR", "Obrisi sve markere i prijedi u Lazy mod");
    clearButton.onClick = [this] { processor.clearMarkers(); };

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

    // Pattern toolbar
    setupButton (randomizeButton, "RANDOMIZE", "Slozi novi nasumicni pattern (R). Zakljucani koraci ostaju.");
    randomizeButton.setColour (juce::TextButton::buttonColourId, Colours::tab);
    randomizeButton.onClick = [this] { processor.randomize(); };

    setupButton (variateButton, "VARIATION", "Promijeni samo dio patterna (V). Koliko - odredjuje AMOUNT.");
    variateButton.setColour (juce::TextButton::buttonColourId, Colours::accentDark);
    variateButton.onClick = [this] { processor.variate(); };

    variationAmount.setTooltip ("Koliki dio patterna VARIATION mijenja");
    variationAmount.setColour (juce::Slider::trackColourId, Colours::accentDark);
    variationAmount.setColour (juce::Slider::backgroundColourId, Colours::display);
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

    historyLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    historyLabel.setJustificationType (juce::Justification::centred);
    historyLabel.setColour (juce::Label::textColourId, Colours::text);
    addAndMakeVisible (historyLabel);

    memoryLabel.setText ("MEMORY", juce::dontSendNotification);
    memoryLabel.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    memoryLabel.setJustificationType (juce::Justification::centredRight);
    memoryLabel.setColour (juce::Label::textColourId, Colours::textDim);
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
    }

    setupButton (unlockButton, "UNLOCK", "Otkljucaj sve korake. Korak zakljucas klikom na traku s brojevima taktova.");
    unlockButton.onClick = [this] { processor.clearLocks(); };

    // Sampler
    setupKnob (volume, "volume", "VOLUME", "Glasnoca");
    setupKnob (attack, "attack", "ATTACK", "Attack svakog slicea");
    setupKnob (release, "release", "RELEASE", "Release nakon note-off");
    setupKnob (bendRange, "bendRange", "BEND", "Pitch bend range u polutonovima. Pattern salje pitch preko pitch benda.");
    setupKnob (rootNote, "rootNote", "ROOT", "Nota prvog slicea; ostali slijede kromatski prema gore");

    setupButton (monoButton, "MONO", "Novi slice prekida prethodni (klasicno za rezane breakove)");
    monoButton.setClickingTogglesState (true);
    monoAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "mono", monoButton);

    setupButton (oneShotButton, "1-SHOT", "Slice svira do kraja bez obzira na duljinu note");
    oneShotButton.setClickingTogglesState (true);
    oneShotAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "oneShot", oneShotButton);

    // Piano roll
    rollViewport.setViewedComponent (&pianoRoll, false);
    rollViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (rollViewport);

    processor.addChangeListener (this);
    refreshAll();
    startTimerHz (30);
}

MainView::~MainView()
{
    processor.removeChangeListener (this);
}

void MainView::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text, const juce::String& tooltip)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    k.slider.setTooltip (tooltip);
    k.slider.setMouseDragSensitivity (180);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, Colours::textDim);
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
    c.label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    c.label.setColour (juce::Label::textColourId, Colours::textDim);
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
    juce::ColourGradient bg (Colours::backgroundHi, 0.0f, 0.0f, Colours::background, 0.0f, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // Brushed-metal stripes.
    g.setColour (juce::Colours::white.withAlpha (0.015f));
    for (int y = 0; y < getHeight(); y += 3)
        g.drawHorizontalLine (y, 0.0f, (float) getWidth());

    // Logo.
    auto logo = headerArea.withWidth (210);
    g.setColour (Colours::accent);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("SLAGALICA", logo.removeFromTop (32), juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("CHOP  -  RANDOMIZE  -  DRAG", logo, juce::Justification::centredLeft);

    SlagalicaLookAndFeel::drawPanel (g, samplePanel, "SAMPLE");
    SlagalicaLookAndFeel::drawPanel (g, chopPanel, "CHOP");
    SlagalicaLookAndFeel::drawPanel (g, patternPanel, "PATTERN");
    SlagalicaLookAndFeel::drawPanel (g, samplerPanel, "SAMPLER");
    SlagalicaLookAndFeel::drawPanel (g, rollPanel, "PIANO ROLL");

    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("klik = sviraj slice   dvoklik = novi marker   povuci marker = pomakni   desni klik = obrisi",
                samplePanel.withHeight (20).withTrimmedLeft (90).withTrimmedRight (12), juce::Justification::centredRight);
    g.drawText ("klik = dodaj / obrisi notu   povuci = pomakni   kotacic = pitch   desni klik = pitch 0   klik na brojeve taktova = zakljucaj korak",
                rollPanel.withHeight (20).withTrimmedLeft (110).withTrimmedRight (12), juce::Justification::centredRight);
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

        auto right = h.removeFromRight (430);
        dragButton.setBounds (right.removeFromRight (170).reduced (0, 4));
        right.removeFromRight (10);
        saveMidiButton.setBounds (right.removeFromRight (110).reduced (0, 7));
        right.removeFromRight (10);
        previewButton.setBounds (right.removeFromRight (120).reduced (0, 7));

        fileLabel.setBounds (h.removeFromTop (h.getHeight() / 2 + 2));
        infoLabel.setBounds (h);
    }

    area.removeFromTop (8);
    samplePanel = area.removeFromTop (210);
    waveform.setBounds (samplePanel.reduced (10).withTrimmedTop (14));

    area.removeFromTop (8);
    auto controls = area.removeFromTop (164);
    chopPanel = controls.removeFromLeft (310);
    controls.removeFromLeft (8);
    samplerPanel = controls.removeFromRight (370);
    controls.removeFromRight (8);
    patternPanel = controls;

    {
        auto inner = chopPanel.reduced (12).withTrimmedTop (16);
        auto col1 = inner.removeFromLeft (104);
        placeChoice (chopMode, col1.removeFromTop (52));
        col1.removeFromTop (8);
        placeChoice (slices, col1.removeFromTop (52));

        inner.removeFromLeft (6);
        placeKnob (sensitivity, inner.removeFromLeft (76).withSizeKeepingCentre (76, 96));

        inner.removeFromLeft (10);
        const int bh = 30, gap = (inner.getHeight() - 3 * bh) / 2;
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
        col1.removeFromTop (8);
        placeChoice (grid, col1.removeFromTop (52));

        inner.removeFromLeft (6);
        const int w = inner.getWidth() / 8;
        for (auto* k : { &density, &repeat, &pitchChance, &pitchRange, &gate, &swing, &humanize, &ratchet })
            placeKnob (*k, inner.removeFromLeft (w).withSizeKeepingCentre (w, 96));
    }

    {
        auto inner = samplerPanel.reduced (12).withTrimmedTop (16);
        auto toggles = inner.removeFromRight (74);
        const int gap = (toggles.getHeight() - 60) / 3;
        toggles.removeFromTop (gap);
        monoButton.setBounds (toggles.removeFromTop (30));
        toggles.removeFromTop (gap);
        oneShotButton.setBounds (toggles.removeFromTop (30));

        inner.removeFromRight (6);
        const int w = inner.getWidth() / 5;
        for (auto* k : { &volume, &attack, &release, &bendRange, &rootNote })
            placeKnob (*k, inner.removeFromLeft (w).withSizeKeepingCentre (w, 96));
    }

    area.removeFromTop (8);
    rollPanel = area;
    auto rollInner = rollPanel.reduced (10).withTrimmedTop (14);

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

    const int contentHeight = pianoRoll.getIdealHeight (rollViewport.getHeight());
    const int scrollbar = contentHeight > rollViewport.getHeight() ? rollViewport.getScrollBarThickness() : 0;
    pianoRoll.setSize (rollViewport.getWidth() - scrollbar, contentHeight);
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
        fileLabel.setText (snap->sample->name, juce::dontSendNotification);
        infoLabel.setText (juce::String (snap->sample->sampleRate, 0) + " Hz   |   "
                               + juce::String (snap->sample->getLengthSeconds(), 2) + " s   |   "
                               + juce::String (snap->numSlices()) + " slices ("
                               + SlagalicaProcessor::noteName (processor.getRootNote()) + " - "
                               + SlagalicaProcessor::noteName (processor.getRootNote() + juce::jmax (0, snap->numSlices() - 1)) + ")   |   "
                               + juce::String (snap->pattern.notes.size()) + " nota",
                           juce::dontSendNotification);
    }
    else
    {
        fileLabel.setText ("Nema samplea", juce::dontSendNotification);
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

    waveform.refresh();
    pianoRoll.refresh();
    resized();   // the piano roll height depends on the number of slices
    repaint (headerArea);
    dragButton.repaint();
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
    if (snap->pattern.notes.empty())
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

//==============================================================================
SlagalicaEditor::SlagalicaEditor (SlagalicaProcessor& p)
    : AudioProcessorEditor (&p), view (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (view);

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
    setLookAndFeel (nullptr);
}

void SlagalicaEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainView::designWidth;
    view.setBounds (0, 0, MainView::designWidth, MainView::designHeight);
    view.setTransform (juce::AffineTransform::scale (scale));
}
