///
/// Generated file. Do not edit.
///
// coverage:ignore-file
// ignore_for_file: type=lint, unused_import
// dart format off

part of 'strings.g.dart';

// Path: <root>
typedef TranslationsEn = Translations; // ignore: unused_element
class Translations with BaseTranslations<AppLocale, Translations> {
	/// Returns the current translations of the given [context].
	///
	/// Usage:
	/// final t = Translations.of(context);
	static Translations of(BuildContext context) => InheritedLocaleData.of<AppLocale, Translations>(context).translations;

	/// You can call this constructor and build your own translation instance of this locale.
	/// Constructing via the enum [AppLocale.build] is preferred.
	Translations({Map<String, Node>? overrides, PluralResolver? cardinalResolver, PluralResolver? ordinalResolver, TranslationMetadata<AppLocale, Translations>? meta})
		: assert(overrides == null, 'Set "translation_overrides: true" in order to enable this feature.'),
		  _meta = meta ?? TranslationMetadata(
		    locale: AppLocale.en,
		    overrides: overrides ?? {},
		    cardinalResolver: cardinalResolver,
		    ordinalResolver: ordinalResolver,
		  ) {
		_meta.setFlatMapFunction(_flatMapFunction);
	}

	/// Metadata for the translations of <en>.
	final TranslationMetadata<AppLocale, Translations> _meta;
	@override TranslationMetadata<AppLocale, Translations> get $meta => _meta;

	/// Access flat map
	dynamic operator[](String key) => _meta.getTranslation(key);

	late final Translations _root = this; // ignore: unused_field

	Translations $copyWith({TranslationMetadata<AppLocale, Translations>? meta}) => Translations(meta: meta ?? this.$meta);

	// Translations
	late final Translations$app$en app = Translations$app$en._(_root);
	late final Translations$step$en step = Translations$step$en._(_root);
	late final Translations$foot$en foot = Translations$foot$en._(_root);
	late final Translations$device$en device = Translations$device$en._(_root);
	late final Translations$measure$en measure = Translations$measure$en._(_root);
	late final Translations$design$en design = Translations$design$en._(_root);
	late final Translations$level$en level = Translations$level$en._(_root);
	late final Translations$verify$en verify = Translations$verify$en._(_root);
	late final Translations$check$en check = Translations$check$en._(_root);
	late final Translations$protection$en protection = Translations$protection$en._(_root);
	late final Translations$error$en error = Translations$error$en._(_root);
	late final Translations$start$en start = Translations$start$en._(_root);
	late final Translations$model$en model = Translations$model$en._(_root);
	late final Translations$connect$en connect = Translations$connect$en._(_root);
	late final Translations$run$en run = Translations$run$en._(_root);
	late final Translations$bandDialog$en bandDialog = Translations$bandDialog$en._(_root);
	late final Translations$levelDialog$en levelDialog = Translations$levelDialog$en._(_root);
	late final Translations$deviceError$en deviceError = Translations$deviceError$en._(_root);
	late final Translations$advice$en advice = Translations$advice$en._(_root);
	late final Translations$learn$en learn = Translations$learn$en._(_root);
	late final Translations$openEar$en openEar = Translations$openEar$en._(_root);
	late final Translations$sound$en sound = Translations$sound$en._(_root);
	late final Translations$importDialog$en importDialog = Translations$importDialog$en._(_root);
}

// Path: app
class Translations$app$en {
	Translations$app$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'OpenANC Designer'
	String get title => 'OpenANC Designer';

	/// en: 'OpenANC engine · {rate} kHz'
	String engine({required Object rate}) => 'OpenANC engine · ${rate} kHz';

	/// en: 'debug firmware {version}'
	String firmware({required Object version}) => 'debug firmware ${version}';

	/// en: 'Left'
	String get left => 'Left';

	/// en: 'Right'
	String get right => 'Right';

	/// en: 'Projects'
	String get projects => 'Projects';
}

// Path: step
class Translations$step$en {
	Translations$step$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Model & hardware'
	String get model => 'Model & hardware';

	/// en: 'Measure'
	String get measure => 'Measure';

	/// en: 'Design'
	String get design => 'Design';

	/// en: 'Verify & export'
	String get verify => 'Verify & export';
}

// Path: foot
class Translations$foot$en {
	Translations$foot$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'The project folder keeps every raw measurement. Later steps only read them.'
	String get measure => 'The project folder keeps every raw measurement. Later steps only read them.';

	/// en: 'The simulation runs the same engine code as the firmware, bit for bit.'
	String get design => 'The simulation runs the same engine code as the firmware, bit for bit.';

	/// en: 'Only debug firmware takes parameters, and only signed ones. Production firmware has them compiled in.'
	String get verify => 'Only debug firmware takes parameters, and only signed ones. Production firmware has them compiled in.';
}

// Path: device
class Translations$device$en {
	Translations$device$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Sample connected'
	String get connected => 'Sample connected';

	/// en: 'Not connected'
	String get disconnected => 'Not connected';

	/// en: 'OHACP debug channel'
	String get channel => 'OHACP debug channel';

	/// en: 'battery {percent}%'
	String battery({required Object percent}) => 'battery ${percent}%';

	/// en: 'Parameters loaded'
	String get loaded => 'Parameters loaded';

	/// en: 'Not loaded'
	String get notLoaded => 'Not loaded';

	/// en: 'Version {design} · signed: development key · {level}'
	String loadedDetail({required Object design, required Object level}) => 'Version ${design} · signed: development key · ${level}';
}

// Path: measure
class Translations$measure$en {
	Translations$measure$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Setup'
	String get settings => 'Setup';

	/// en: 'Calibration'
	String get calibration => 'Calibration';

	/// en: 'not connected'
	String get none => 'not connected';

	/// en: 'OHACP debug channel'
	String get sourceChannel => 'OHACP debug channel';

	/// en: 'Stimulus'
	String get stimulus => 'Stimulus';

	/// en: 'Log sweep 20 Hz–20 kHz · {repeats} averages'
	String sweep({required Object repeats}) => 'Log sweep 20 Hz–20 kHz · ${repeats} averages';

	/// en: 'Measurements'
	String get items => 'Measurements';

	/// en: '{count} fittings each'
	String wanted({required Object count}) => '${count} fittings each';

	/// en: 'Path'
	String get path => 'Path';

	/// en: 'Fitting'
	String get fitting => 'Fitting';

	/// en: 'Secondary path'
	String get secondary => 'Secondary path';

	/// en: 'speaker → inner mic'
	String get secondaryHint => 'speaker → inner mic';

	/// en: 'Primary path'
	String get primary => 'Primary path';

	/// en: 'outside → outer and inner mic'
	String get primaryHint => 'outside → outer and inner mic';

	/// en: 'Passive isolation'
	String get passive => 'Passive isolation';

	/// en: 'outside → eardrum (ANC off)'
	String get passiveHint => 'outside → eardrum (ANC off)';

	/// en: 'Open ear'
	String get open => 'Open ear';

	/// en: 'no earphone, transparency target'
	String get openHint => 'no earphone, transparency target';

	/// en: 'Done'
	String get complete => 'Done';

	/// en: 'Repeat {count}'
	String again({required Object count}) => 'Repeat ${count}';

	/// en: '{count} to go'
	String missing({required Object count}) => '${count} to go';

	/// en: 'Once is enough'
	String get once => 'Once is enough';

	/// en: '{path} · {quantity}'
	String chart({required Object path, required Object quantity}) => '${path} · ${quantity}';

	/// en: 'Level'
	String get magnitude => 'Level';

	/// en: 'Phase'
	String get phase => 'Phase';

	/// en: 'Coherence'
	String get coherence => 'Coherence';

	/// en: 'level (dB)'
	String get magnitudeUnit => 'level (dB)';

	/// en: 'phase (°)'
	String get phaseUnit => 'phase (°)';

	/// en: 'Fitting {number}'
	String fittingNumber({required Object number}) => 'Fitting ${number}';

	/// en: 'Fittings {from}–{to}'
	String fittingRange({required Object from, required Object to}) => 'Fittings ${from}–${to}';

	/// en: 'Fitting {number}: about {drop} dB lower than the others below 200 Hz, coherence {coherence} there. It may not seal (leak). Leaky fittings happen in real use: keep it as the worst case, or refit and measure again.'
	String leak({required Object number, required Object drop, required Object coherence}) => 'Fitting ${number}: about ${drop} dB lower than the others below 200 Hz, coherence ${coherence} there. It may not seal (leak). Leaky fittings happen in real use: keep it as the worst case, or refit and measure again.';

	/// en: 'Keep as worst case'
	String get keep => 'Keep as worst case';

	/// en: 'Repeat fitting {number}'
	String repeat({required Object number}) => 'Repeat fitting ${number}';

	/// en: 'Measure fitting {number}'
	String start({required Object number}) => 'Measure fitting ${number}';

	/// en: 'Nothing measured yet'
	String get empty => 'Nothing measured yet';

	/// en: 'Cannot read {file}'
	String damaged({required Object file}) => 'Cannot read ${file}';

	/// en: 'Earphone microphones'
	String get earphoneMics => 'Earphone microphones';

	/// en: 'Ear simulator microphone'
	String get earMic => 'Ear simulator microphone';

	/// en: '{name} · input {number}'
	String input({required Object name, required Object number}) => '${name} · input ${number}';

	/// en: 'Loudspeaker'
	String get speaker => 'Loudspeaker';

	/// en: 'System default output'
	String get standardOutput => 'System default output';

	/// en: '{db} dB · {day} ✓'
	String calibrated({required Object db, required Object day}) => '${db} dB · ${day} ✓';

	/// en: 'Sound card'
	String get setUp => 'Sound card';

	/// en: 'Import files'
	String get importFiles => 'Import files';

	/// en: 'Measure the open ear'
	String get openStart => 'Measure the open ear';

	/// en: 'level at the eardrum ({unit})'
	String earLevel({required Object unit}) => 'level at the eardrum (${unit})';

	/// en: 'Open ear (no earphone)'
	String get openCurve => 'Open ear (no earphone)';

	/// en: 'The difference between the lines is what the earphone keeps out without noise cancellation, and what transparency has to give back.'
	String get isolation => 'The difference between the lines is what the earphone keeps out without noise cancellation, and what transparency has to give back.';
}

// Path: design
class Translations$design$en {
	Translations$design$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Feedforward'
	String get feedforward => 'Feedforward';

	/// en: 'Feedback'
	String get feedback => 'Feedback';

	/// en: 'Music'
	String get music => 'Music';

	/// en: 'Transparency'
	String get transparency => 'Transparency';

	/// en: 'Feedforward filter (dB)'
	String get fitTitle => 'Feedforward filter (dB)';

	/// en: 'Shaded: fit band'
	String get bandHint => 'Shaded: fit band';

	/// en: 'Target (from measurements)'
	String get target => 'Target (from measurements)';

	/// en: 'Fit ({sections} sections)'
	String fit({required Object sections}) => 'Fit (${sections} sections)';

	/// en: 'Sections'
	String get sections => 'Sections';

	/// en: 'Fit band'
	String get band => 'Fit band';

	/// en: 'Custom'
	String get custom => 'Custom';

	/// en: 'Gain limit outside the band (less hiss)'
	String get outside => 'Gain limit outside the band (less hiss)';

	/// en: 'Predicted reduction (dB)'
	String get predicted => 'Predicted reduction (dB)';

	/// en: 'At the earphone's inner microphone, relative to ANC off'
	String get atInnerMic => 'At the earphone\'s inner microphone, relative to ANC off';

	/// en: 'Prediction'
	String get prediction => 'Prediction';

	/// en: 'Total'
	String get total => 'Total';

	/// en: 'Shaded: range of {count} fittings'
	String range({required Object count}) => 'Shaded: range of ${count} fittings';

	/// en: 'Stability · worst fitting'
	String get stability => 'Stability · worst fitting';

	/// en: 'Pass'
	String get pass => 'Pass';

	/// en: 'phase margin needs ≥ {value}°'
	String phaseMargin({required Object value}) => 'phase margin\nneeds ≥ ${value}°';

	/// en: 'dB gain margin needs ≥ {value} dB'
	String gainMargin({required Object value}) => 'dB gain margin\nneeds ≥ ${value} dB';

	/// en: '{count} fittings'
	String allFittings({required Object count}) => '${count} fittings';

	/// en: 'All stable ✓'
	String get allStable => 'All stable ✓';

	/// en: 'Rounded to firmware format'
	String get quantized => 'Rounded to firmware format';

	/// en: 'within {value} dB ✓'
	String deviation({required Object value}) => 'within ${value} dB ✓';

	/// en: 'Filter poles'
	String get poles => 'Filter poles';

	/// en: 'No feedback in use, so it cannot oscillate.'
	String get noFeedback => 'No feedback in use, so it cannot oscillate.';

	/// en: 'Levels'
	String get levels => 'Levels';

	/// en: 'Apps switch only between these'
	String get levelsHint => 'Apps switch only between these';

	/// en: 'FF {ff}% · FB {fb}%'
	String levelBoth({required Object ff, required Object fb}) => 'FF ${ff}% · FB ${fb}%';

	/// en: 'FF {ff}%'
	String levelFeedforward({required Object ff}) => 'FF ${ff}%';

	/// en: 'see Transparency'
	String get levelTransparency => 'see Transparency';

	/// en: 'Output and load'
	String get output => 'Output and load';

	/// en: 'Output limit'
	String get limit => 'Output limit';

	/// en: 'Filters'
	String get filters => 'Filters';

	/// en: 'FF {ff} + FB {fb} + music {music}'
	String filterCount({required Object ff, required Object fb, required Object music}) => 'FF ${ff} + FB ${fb} + music ${music}';

	/// en: 'Load (estimate)'
	String get load => 'Load (estimate)';

	/// en: 'about {value} million MAC/s'
	String loadValue({required Object value}) => 'about ${value} million MAC/s';

	/// en: 'Measure the CPU load on the chip. This only counts sections and the sample rate.'
	String get loadHint => 'Measure the CPU load on the chip. This only counts sections and the sample rate.';

	/// en: 'Save as new version'
	String get save => 'Save as new version';

	/// en: 'Saved as version {number}'
	String saved({required Object number}) => 'Saved as version ${number}';

	/// en: 'Next'
	String get next => 'Next';

	/// en: 'Calculating …'
	String get running => 'Calculating …';

	/// en: 'Edit'
	String get edit => 'Edit';

	/// en: 'No export'
	String get cannotExport => 'No export';

	/// en: 'No usable filter found'
	String get notFound => 'No usable filter found';

	/// en: 'Feedback loop gain (dB)'
	String get loopTitle => 'Feedback loop gain (dB)';

	/// en: 'Shaded: feedback band'
	String get loopBandHint => 'Shaded: feedback band';

	/// en: 'Feedback band'
	String get loopBand => 'Feedback band';

	/// en: 'Mean'
	String get mean => 'Mean';

	/// en: 'Off'
	String get off => 'Off';

	/// en: 'The tool takes the largest gain that keeps the margins on every fitting.'
	String get loopHint => 'The tool takes the largest gain that keeps the margins on every fitting.';

	/// en: 'Music filter (dB)'
	String get musicTitle => 'Music filter (dB)';

	/// en: 'Keeps the feedback from cancelling the music. Needs the feedback filter.'
	String get musicHint => 'Keeps the feedback from cancelling the music. Needs the feedback filter.';

	/// en: 'Transparency · sound to add (dB)'
	String get transparencyTitle => 'Transparency · sound to add (dB)';

	/// en: 'Shaded: transparency band'
	String get transparencyBandHint => 'Shaded: transparency band';

	/// en: 'Transparency band'
	String get transparencyBand => 'Transparency band';

	/// en: 'Target (open ear − worn)'
	String get transparencyTarget => 'Target (open ear − worn)';

	/// en: 'Prediction'
	String get transparencyResult => 'Prediction';

	/// en: 'None'
	String get transparencyOff => 'None';

	/// en: 'Difference from the target'
	String get difference => 'Difference from the target';

	/// en: 'Mean difference inside the band; a prediction, not measured.'
	String get differenceHint => 'Mean difference inside the band; a prediction, not measured.';

	/// en: 'Measurements missing'
	String get needTitle => 'Measurements missing';

	/// en: 'Transparency needs “Passive isolation” and “Open ear”. Measure them with the ear simulator, or import files.'
	String get needHint => 'Transparency needs “Passive isolation” and “Open ear”. Measure them with the ear simulator, or import files.';

	/// en: 'Go to Measure'
	String get goMeasure => 'Go to Measure';

	/// en: 'Measure at least one fitting first'
	String get needMeasurements => 'Measure at least one fitting first';
}

// Path: level
class Translations$level$en {
	Translations$level$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Strong'
	String get strong => 'Strong';

	/// en: 'Medium'
	String get medium => 'Medium';

	/// en: 'Weak'
	String get weak => 'Weak';

	/// en: 'Weak (wind)'
	String get wind => 'Weak (wind)';

	/// en: 'Full'
	String get full => 'Full';
}

// Path: verify
class Translations$verify$en {
	Translations$verify$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Measured reduction (dB)'
	String get measured => 'Measured reduction (dB)';

	/// en: 'Measured'
	String get badge => 'Measured';

	/// en: 'Measured mean (shaded: {count} fittings)'
	String average({required Object count}) => 'Measured mean (shaded: ${count} fittings)';

	/// en: 'Prediction of the design'
	String get designed => 'Prediction of the design';

	/// en: 'Not measured yet'
	String get notMeasured => 'Not measured yet';

	/// en: 'Each fitting'
	String get perFitting => 'Each fitting';

	/// en: 'Mean 100 Hz–1 kHz'
	String get mean => 'Mean 100 Hz–1 kHz';

	/// en: 'Largest boost'
	String get boost => 'Largest boost';

	/// en: 'Added noise'
	String get noise => 'Added noise';

	/// en: 'Result'
	String get result => 'Result';

	/// en: 'Pass'
	String get pass => 'Pass';

	/// en: 'Fail'
	String get fail => 'Fail';

	/// en: '+{db} dB @ {frequency}'
	String boostValue({required Object db, required Object frequency}) => '+${db} dB @ ${frequency}';

	/// en: 'To pass: mean reduction ≥ {reduction} dB, boost ≤ {boost} dB, added noise ≤ {noise} dB(A).'
	String criteria({required Object reduction, required Object boost, required Object noise}) => 'To pass: mean reduction ≥ ${reduction} dB, boost ≤ ${boost} dB, added noise ≤ ${noise} dB(A).';

	/// en: 'Protection tests'
	String get protection => 'Protection tests';

	/// en: 'Hand cupped over the earphone'
	String get cupped => 'Hand cupped over the earphone';

	/// en: 'Earphone pulled halfway out'
	String get pulled => 'Earphone pulled halfway out';

	/// en: '110 dB impact'
	String get impact => '110 dB impact';

	/// en: 'Outer microphone blocked'
	String get blocked => 'Outer microphone blocked';

	/// en: 'to do'
	String get pending => 'to do';

	/// en: 'Start next'
	String get startNext => 'Start next';

	/// en: 'Export'
	String get export => 'Export';

	/// en: 'Firmware header'
	String get header => 'Firmware header';

	/// en: '{file}, compiled into the firmware; names the design version and the data hash'
	String headerHint({required Object file}) => '${file}, compiled into the firmware; names the design version and the data hash';

	/// en: 'Export debug version'
	String get exportDebug => 'Export debug version';

	/// en: 'Design report'
	String get report => 'Design report';

	/// en: 'Measurements, margins, prediction, parameter hashes'
	String get reportHint => 'Measurements, margins, prediction, parameter hashes';

	/// en: 'Export'
	String get exportReport => 'Export';

	/// en: 'Chip vendor format'
	String get vendor => 'Chip vendor format';

	/// en: 'For chips with their own ANC; each chip needs an adapter'
	String get vendorHint => 'For chips with their own ANC; each chip needs an adapter';

	/// en: 'Chip not supported yet'
	String get vendorNone => 'Chip not supported yet';

	/// en: 'Production parameters need every measurement and protection test passed:'
	String get productionHint => 'Production parameters need every measurement and protection test passed:';

	/// en: 'Export for production ({count} left)'
	String production({required Object count}) => 'Export for production (${count} left)';

	/// en: 'No design version saved yet'
	String get noDesign => 'No design version saved yet';

	/// en: 'Exported to {path}'
	String exported({required Object path}) => 'Exported to ${path}';

	/// en: 'Measure fitting {number}'
	String measureFitting({required Object number}) => 'Measure fitting ${number}';

	/// en: 'Export for production'
	String get productionReady => 'Export for production';

	/// en: 'stopped by itself after {ms} ms'
	String stoppedAfter({required Object ms}) => 'stopped by itself after ${ms} ms';

	/// en: 'stopped by itself, no howling'
	String get stopped => 'stopped by itself, no howling';

	/// en: 'no howling'
	String get quiet => 'no howling';

	/// en: 'howling: failed'
	String get howled => 'howling: failed';

	/// en: ': '
	String get colon => ': ';

	/// en: 'Inner mic'
	String get atInner => 'Inner mic';

	/// en: 'Eardrum'
	String get atEar => 'Eardrum';

	/// en: 'At the eardrum of the ear simulator, relative to ANC off'
	String get atEarHint => 'At the eardrum of the ear simulator, relative to ANC off';

	/// en: 'Mean at the eardrum'
	String get earMean => 'Mean at the eardrum';

	/// en: ' All at the inner microphone; the values at the eardrum are for information.'
	String get criteriaEar => ' All at the inner microphone; the values at the eardrum are for information.';
}

// Path: check
class Translations$check$en {
	Translations$check$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Measure the design, fitting {number}'
	String title({required Object number}) => 'Measure the design, fitting ${number}';

	/// en: 'Load the parameters'
	String get load => 'Load the parameters';

	/// en: 'Version {design} · {level}'
	String loadHint({required Object design, required Object level}) => 'Version ${design} · ${level}';

	/// en: 'Noise reduction'
	String get noise => 'Noise reduction';

	/// en: 'The computer plays noise; recorded with ANC off and on'
	String get noiseHint => 'The computer plays noise; recorded with ANC off and on';

	/// en: 'Added noise'
	String get quiet => 'Added noise';

	/// en: 'No noise; recorded with ANC off and on · keep quiet'
	String get quietHint => 'No noise; recorded with ANC off and on · keep quiet';
}

// Path: protection
class Translations$protection$en {
	Translations$protection$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Protection test {number} of {count}: {name}'
	String title({required Object number, required Object count, required Object name}) => 'Protection test ${number} of ${count}: ${name}';

	/// en: 'After “Start”, cup your hand tightly over the earphone within 10 seconds, then let go. {listen}'
	String cupped({required Object listen}) => 'After “Start”, cup your hand tightly over the earphone within 10 seconds, then let go. ${listen}';

	/// en: 'After “Start”, pull the earphone halfway out within 10 seconds, then push it back. {listen}'
	String pulled({required Object listen}) => 'After “Start”, pull the earphone halfway out within 10 seconds, then push it back. ${listen}';

	/// en: 'After “Start”, make one impact sound of 110 dB next to the earphone within 10 seconds. {listen}'
	String impact({required Object listen}) => 'After “Start”, make one impact sound of 110 dB next to the earphone within 10 seconds. ${listen}';

	/// en: 'After “Start”, block the outer microphone with a finger within 10 seconds, then let go. {listen}'
	String blocked({required Object listen}) => 'After “Start”, block the outer microphone with a finger within 10 seconds, then let go. ${listen}';

	/// en: 'The computer records it, to see whether the ANC howls and whether it stops by itself.'
	String get listen => 'The computer records it, to see whether the ANC howls and whether it stops by itself.';

	/// en: 'Cup it now'
	String get nowCupped => 'Cup it now';

	/// en: 'Pull it halfway out now'
	String get nowPulled => 'Pull it halfway out now';

	/// en: 'Make the impact now'
	String get nowImpact => 'Make the impact now';

	/// en: 'Block it now'
	String get nowBlocked => 'Block it now';

	/// en: 'No lasting howl'
	String get noHowl => 'No lasting howl';

	/// en: 'No howling recorded'
	String get noHowlHint => 'No howling recorded';

	/// en: 'Longest {ms} ms, at most {limit} ms allowed'
	String shortHowl({required Object ms, required Object limit}) => 'Longest ${ms} ms, at most ${limit} ms allowed';

	/// en: 'A lasting howl'
	String get howl => 'A lasting howl';

	/// en: 'Longest {ms} ms, at most {limit} ms allowed'
	String howlHint({required Object ms, required Object limit}) => 'Longest ${ms} ms, at most ${limit} ms allowed';

	/// en: 'The ANC stopped by itself'
	String get stopped => 'The ANC stopped by itself';

	/// en: 'It began to stop {ms} ms after the sound grew'
	String stoppedAfter({required Object ms}) => 'It began to stop ${ms} ms after the sound grew';

	/// en: 'The ANC did not stop'
	String get running => 'The ANC did not stop';

	/// en: 'No howling, so there was no need'
	String get runningFine => 'No howling, so there was no need';

	/// en: 'It howled and should have stopped'
	String get runningBad => 'It howled and should have stopped';

	/// en: 'Did you hear howling or distortion?'
	String get question => 'Did you hear howling or distortion?';

	/// en: 'No'
	String get no => 'No';

	/// en: 'Yes'
	String get yes => 'Yes';

	/// en: 'Repeat'
	String get again => 'Repeat';

	/// en: 'Passed, next'
	String get next => 'Passed, next';

	/// en: 'Passed, done'
	String get last => 'Passed, done';

	/// en: 'Record as failed'
	String get failed => 'Record as failed';
}

// Path: error
class Translations$error$en {
	Translations$error$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'project.ini has an error'
	String get project => 'project.ini has an error';

	/// en: 'Measurement files are missing or damaged'
	String get measurements => 'Measurement files are missing or damaged';

	/// en: 'No usable filter found. Every fitting has to keep the stability margins, and the gain outside the band is limited. Narrow the band or change the number of sections.'
	String get design => 'No usable filter found. Every fitting has to keep the stability margins, and the gain outside the band is limited. Narrow the band or change the number of sections.';

	/// en: 'The files cannot be written'
	String get export => 'The files cannot be written';

	/// en: 'No path can be calculated from this recording'
	String get path => 'No path can be calculated from this recording';

	/// en: 'There is a problem with the design key'
	String get key => 'There is a problem with the design key';

	/// en: 'The program failed'
	String get internal => 'The program failed';
}

// Path: start
class Translations$start$en {
	Translations$start$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'New project'
	String get newProject => 'New project';

	/// en: 'Open project folder'
	String get openFolder => 'Open project folder';

	/// en: 'Recent projects'
	String get recent => 'Recent projects';

	/// en: 'Open'
	String get open => 'Open';

	/// en: 'today {time}'
	String today({required Object time}) => 'today ${time}';

	/// en: 'yesterday'
	String get yesterday => 'yesterday';

	/// en: 'One project per earphone: measure and design left and right separately.'
	String get onePerSide => 'One project per earphone: measure and design left and right separately.';
}

// Path: model
class Translations$model$en {
	Translations$model$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Earphone'
	String get earphone => 'Earphone';

	/// en: 'Model name'
	String get name => 'Model name';

	/// en: 'Which side'
	String get side => 'Which side';

	/// en: 'Chip'
	String get chip => 'Chip';

	/// en: '(optional)'
	String get optional => '(optional)';

	/// en: 'ANC path sample rate'
	String get rate => 'ANC path sample rate';

	/// en: 'Notes on the microphone positions'
	String get mics => 'Notes on the microphone positions';

	/// en: 'To pass'
	String get pass => 'To pass';

	/// en: 'Step 4 judges every fitting by this'
	String get passHint => 'Step 4 judges every fitting by this';

	/// en: 'Mean reduction 100 Hz–1 kHz, at least'
	String get reduction => 'Mean reduction 100 Hz–1 kHz, at least';

	/// en: 'Largest boost, at most'
	String get boost => 'Largest boost, at most';

	/// en: 'Added noise, at most'
	String get noise => 'Added noise, at most';

	/// en: 'Safety'
	String get safety => 'Safety';

	/// en: 'Nothing is exported below this'
	String get safetyHint => 'Nothing is exported below this';

	/// en: 'Phase margin, at least'
	String get phaseMargin => 'Phase margin, at least';

	/// en: 'Gain margin, at least'
	String get gainMargin => 'Gain margin, at least';

	/// en: 'Output limit'
	String get limit => 'Output limit';

	/// en: '{from} to {to}'
	String range({required Object from, required Object to}) => '${from} to ${to}';

	/// en: 'Design key'
	String get key => 'Design key';

	/// en: 'Ready'
	String get keyMade => 'Ready';

	/// en: 'Missing'
	String get keyMissing => 'Missing';

	/// en: 'Only debug firmware with this key takes parameters from this project. Give design_key.h to the firmware engineer and keep it private.'
	String get keyHint => 'Only debug firmware with this key takes parameters from this project. Give design_key.h to the firmware engineer and keep it private.';

	/// en: 'Make a key'
	String get keyCreate => 'Make a key';

	/// en: 'Show in folder'
	String get showInFolder => 'Show in folder';

	/// en: 'Project folder'
	String get folder => 'Project folder';

	/// en: 'Open folder'
	String get openFolder => 'Open folder';

	/// en: 'After changing the sample rate, measure again.'
	String get foot => 'After changing the sample rate, measure again.';
}

// Path: connect
class Translations$connect$en {
	Translations$connect$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Connect'
	String get button => 'Connect';

	/// en: 'Connect the sample'
	String get title => 'Connect the sample';

	/// en: 'Turn the earphone on and keep it near the computer. It needs debug firmware with the key of this project.'
	String get hint => 'Turn the earphone on and keep it near the computer. It needs debug firmware with the key of this project.';

	/// en: 'The example project has a simulated earphone. You do not need a real one.'
	String get hintSimulated => 'The example project has a simulated earphone. You do not need a real one.';

	/// en: 'Find the earphone'
	String get find => 'Find the earphone';

	/// en: '{model} · debug firmware {version}'
	String found({required Object model, required Object version}) => '${model} · debug firmware ${version}';

	/// en: 'Bind this computer'
	String get bind => 'Bind this computer';

	/// en: 'Confirm with the button on the earphone. Once per project.'
	String get bindHint => 'Confirm with the button on the earphone. Once per project.';

	/// en: 'Check the debug functions'
	String get check => 'Check the debug functions';

	/// en: 'Cancel'
	String get cancel => 'Cancel';

	/// en: 'Try again'
	String get retry => 'Try again';
}

// Path: run
class Translations$run$en {
	Translations$run$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Measure fitting {number}'
	String title({required Object number}) => 'Measure fitting ${number}';

	/// en: 'Put the earphone on the ear simulator again. Do not touch it or the cables until everything is done.'
	String get hint => 'Put the earphone on the ear simulator again. Do not touch it or the cables until everything is done.';

	/// en: 'The earphone plays {repeats} sweeps · keep quiet'
	String sweepHint({required Object repeats}) => 'The earphone plays ${repeats} sweeps · keep quiet';

	/// en: 'The loudspeaker plays noise'
	String get noiseHint => 'The loudspeaker plays noise';

	/// en: '{seconds} s left'
	String left({required Object seconds}) => '${seconds} s left';

	/// en: 'copying to the computer'
	String get copying => 'copying to the computer';

	/// en: 'recorded by the ear simulator · skipped without a sound card'
	String get passiveHint => 'recorded by the ear simulator · skipped without a sound card';

	/// en: 'Start'
	String get begin => 'Start';

	/// en: 'Stop'
	String get stop => 'Stop';

	/// en: 'Done'
	String get close => 'Done';

	/// en: 'recorded by the ear simulator at the same time'
	String get passiveBeside => 'recorded by the ear simulator at the same time';
}

// Path: bandDialog
class Translations$bandDialog$en {
	Translations$bandDialog$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Feedforward band'
	String get feedforward => 'Feedforward band';

	/// en: 'Feedback band'
	String get feedback => 'Feedback band';

	/// en: 'Transparency band'
	String get transparency => 'Transparency band';

	/// en: 'From'
	String get from => 'From';

	/// en: 'To'
	String get to => 'To';

	/// en: 'Gain limit outside the band'
	String get outside => 'Gain limit outside the band';

	/// en: 'Lower is steadier: walking and wind trip the protection less often, but the reduction inside the band gets worse.'
	String get hint => 'Lower is steadier: walking and wind trip the protection less often, but the reduction inside the band gets worse.';

	/// en: 'Cancel'
	String get cancel => 'Cancel';

	/// en: 'OK'
	String get ok => 'OK';
}

// Path: levelDialog
class Translations$levelDialog$en {
	Translations$levelDialog$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Edit levels'
	String get title => 'Edit levels';

	/// en: 'Level'
	String get level => 'Level';

	/// en: '{name} (default)'
	String first({required Object name}) => '${name} (default)';

	/// en: 'Delete'
	String get delete => 'Delete';

	/// en: 'Add level'
	String get add => 'Add level';

	/// en: 'The first level is the default of the earphone. The margins are checked for every level.'
	String get hint => 'The first level is the default of the earphone. The margins are checked for every level.';
}

// Path: deviceError
class Translations$deviceError$en {
	Translations$deviceError$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'No earphone found. Is it on, near the computer and not connected to another app?'
	String get notFound => 'No earphone found. Is it on, near the computer and not connected to another app?';

	/// en: 'Bluetooth is not available on this computer, or this app may not use it.'
	String get noBluetooth => 'Bluetooth is not available on this computer, or this app may not use it.';

	/// en: 'This earphone has no debug firmware with ANC debugging.'
	String get noDebugFirmware => 'This earphone has no debug firmware with ANC debugging.';

	/// en: 'This earphone has no offline storage, so it cannot measure.'
	String get noStorage => 'This earphone has no offline storage, so it cannot measure.';

	/// en: 'The earphone did not accept the binding. Try again and confirm with its button.'
	String get notBound => 'The earphone did not accept the binding. Try again and confirm with its button.';

	/// en: 'The earphone does not know this computer any more; it may have been reset. Bind it again.'
	String get bindingUnknown => 'The earphone does not know this computer any more; it may have been reset. Bind it again.';

	/// en: 'This is not the earphone this project is bound to.'
	String get otherEarphone => 'This is not the earphone this project is bound to.';

	/// en: 'The connection to the earphone was lost.'
	String get lost => 'The connection to the earphone was lost.';

	/// en: 'The earphone is in a call or recording. Try again later.'
	String get busy => 'The earphone is in a call or recording. Try again later.';

	/// en: 'The storage of the earphone is too full for this measurement.'
	String get storageFull => 'The storage of the earphone is too full for this measurement.';

	/// en: 'The measurement was interrupted, for example by a call. Repeat it.'
	String get interrupted => 'The measurement was interrupted, for example by a call. Repeat it.';

	/// en: 'Data is missing, so this measurement cannot be used. Repeat it.'
	String get gaps => 'Data is missing, so this measurement cannot be used. Repeat it.';

	/// en: 'A microphone was overloaded. Turn the sound down and repeat.'
	String get overload => 'A microphone was overloaded. Turn the sound down and repeat.';

	/// en: 'The firmware does not allow this level or these parameters.'
	String get limits => 'The firmware does not allow this level or these parameters.';

	/// en: 'Wrong key: the firmware does not have the key of this project.'
	String get wrongKey => 'Wrong key: the firmware does not have the key of this project.';

	/// en: 'The noise was too quiet, or the room too loud. Turn the loudspeaker up and repeat.'
	String get noiseWeak => 'The noise was too quiet, or the room too loud. Turn the loudspeaker up and repeat.';

	/// en: 'No path can be calculated from this recording. Repeat it.'
	String get path => 'No path can be calculated from this recording. Repeat it.';

	/// en: 'Stopped.'
	String get cancelled => 'Stopped.';

	/// en: 'Something failed. Try again.'
	String get other => 'Something failed. Try again.';

	/// en: 'This design version has no signed parameters; it may have been saved before the key was made. Save a new version in “Design”.'
	String get noBlock => 'This design version has no signed parameters; it may have been saved before the key was made. Save a new version in “Design”.';

	/// en: 'The earphone’s protection stopped the ANC: this design is not stable here. Lower the feedback gain, or make the feedback band narrower.'
	String get unstable => 'The earphone’s protection stopped the ANC: this design is not stable here. Lower the feedback gain, or make the feedback band narrower.';

	/// en: 'The sound card is gone. Connect it and measure again.'
	String get soundLost => 'The sound card is gone. Connect it and measure again.';

	/// en: 'The ear simulator cannot be recorded: the system does not allow it. Let OpenANC Designer use the microphone in the system settings.'
	String get earDenied => 'The ear simulator cannot be recorded: the system does not allow it. Let OpenANC Designer use the microphone in the system settings.';

	/// en: 'The ear simulator microphone gives no signal. Check its cable, its power and the input of the sound card.'
	String get earSilent => 'The ear simulator microphone gives no signal. Check its cable, its power and the input of the sound card.';

	/// en: 'The ear simulator microphone is overloaded. Lower the input gain of the sound card and repeat. The open ear and passive isolation measured before have to be repeated too.'
	String get earOverload => 'The ear simulator microphone is overloaded. Lower the input gain of the sound card and repeat. The open ear and passive isolation measured before have to be repeated too.';

	/// en: 'The loudspeaker noise is not loud enough above the background. Turn it up and repeat. The open ear and passive isolation measured before have to be repeated too.'
	String get earWeak => 'The loudspeaker noise is not loud enough above the background. Turn it up and repeat. The open ear and passive isolation measured before have to be repeated too.';
}

// Path: advice
class Translations$advice$en {
	Translations$advice$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Suggestion'
	String get badge => 'Suggestion';

	/// en: 'All {count}'
	String all({required Object count}) => 'All ${count}';

	/// en: 'Suggestions'
	String get title => 'Suggestions';

	/// en: 'Close'
	String get close => 'Close';

	/// en: 'Nothing changes until you press a button, and you can always change it back. Trials are predictions; trust the measurement.'
	String get note => 'Nothing changes until you press a button, and you can always change it back. Trials are predictions; trust the measurement.';

	/// en: '{title}.'
	String sentence({required Object title}) => '${title}.';

	/// en: 'Fitting {number} leaks and reduces least'
	String leakTitle({required Object number}) => 'Fitting ${number} leaks and reduces least';

	/// en: 'Below 200 Hz it is about {drop} dB weaker than the others, and it reduces least. Check the tip size and the seal of the nozzle, then repeat it.'
	String leakText({required Object drop}) => 'Below 200 Hz it is about ${drop} dB weaker than the others, and it reduces least. Check the tip size and the seal of the nozzle, then repeat it.';

	/// en: 'Fitting {number} leaks and reduces least. Improve the seal first, then repeat it.'
	String leakShort({required Object number}) => 'Fitting ${number} leaks and reduces least. Improve the seal first, then repeat it.';

	/// en: '{change} brings the boost within the limit'
	String within({required Object change}) => '${change} brings the boost within the limit';

	/// en: '{change} reduces more'
	String better({required Object change}) => '${change} reduces more';

	/// en: 'Feedforward with {count} sections'
	String feedforwardSections({required Object count}) => 'Feedforward with ${count} sections';

	/// en: 'Feedforward band {band}'
	String feedforwardBand({required Object band}) => 'Feedforward band ${band}';

	/// en: 'Using feedback'
	String get feedback => 'Using feedback';

	/// en: 'Feedback with {count} sections'
	String feedbackSections({required Object count}) => 'Feedback with ${count} sections';

	/// en: 'Feedback band {band}'
	String feedbackBand({required Object band}) => 'Feedback band ${band}';

	/// en: 'Trial: the boost at {frequency} falls from {from} to {to} dB; the limit is {limit} dB. {reduction}{load}.'
	String withinText({required Object frequency, required Object from, required Object to, required Object limit, required Object reduction, required Object load}) => 'Trial: the boost at ${frequency} falls from ${from} to ${to} dB; the limit is ${limit} dB. ${reduction}${load}.';

	/// en: 'The mean reduction stays the same'
	String get reductionSame => 'The mean reduction stays the same';

	/// en: 'The mean reduction changes from {from} to {to} dB'
	String reductionChanged({required Object from, required Object to}) => 'The mean reduction changes from ${from} to ${to} dB';

	/// en: ', with about {percent}% more computation'
	String loadMore({required Object percent}) => ', with about ${percent}% more computation';

	/// en: 'Trial: the mean reduction grows from {from} to {to} dB, with a largest boost of {boost} dB{load}. The margins still hold.'
	String betterText({required Object from, required Object to, required Object boost, required Object load}) => 'Trial: the mean reduction grows from ${from} to ${to} dB, with a largest boost of ${boost} dB${load}. The margins still hold.';

	/// en: 'Trial: the mean reduction grows from {from} to {to} dB{load}. The largest boost is {boost} dB, above the limit of {limit} dB, so there is more to do afterwards.'
	String betterOver({required Object from, required Object to, required Object load, required Object boost, required Object limit}) => 'Trial: the mean reduction grows from ${from} to ${to} dB${load}. The largest boost is ${boost} dB, above the limit of ${limit} dB, so there is more to do afterwards.';

	/// en: 'Use {value}'
	String changeTo({required Object value}) => 'Use ${value}';

	/// en: 'Use feedback'
	String get useFeedback => 'Use feedback';

	/// en: '{count} sections'
	String sections({required Object count}) => '${count} sections';

	/// en: 'With a hand over it'
	String get howlCupped => 'With a hand over it';

	/// en: 'Pulled halfway out'
	String get howlPulled => 'Pulled halfway out';

	/// en: 'At the impact'
	String get howlImpact => 'At the impact';

	/// en: 'With the outer microphone blocked'
	String get howlBlocked => 'With the outer microphone blocked';

	/// en: '{when}, it howled for {ms} ms'
	String howled({required Object when, required Object ms}) => '${when}, it howled for ${ms} ms';

	/// en: '{when}, there was howling or distortion'
	String heard({required Object when}) => '${when}, there was howling or distortion';

	/// en: '{title}. Raise the gain margin to {db} dB. {trial}'
	String howlShort({required Object title, required Object db, required Object trial}) => '${title}. Raise the gain margin to ${db} dB. ${trial}';

	/// en: 'The feedback gain is too high. Raise the gain margin from {from} to {to} dB, save a new version in “Design”, and measure again. {trial}'
	String howlText({required Object from, required Object to, required Object trial}) => 'The feedback gain is too high. Raise the gain margin from ${from} to ${to} dB, save a new version in “Design”, and measure again. ${trial}';

	/// en: 'Trial: {db} dB less mean reduction.'
	String trialLess({required Object db}) => 'Trial: ${db} dB less mean reduction.';

	/// en: 'Trial: hardly any less reduction.'
	String get trialSame => 'Trial: hardly any less reduction.';

	/// en: 'Measured {db} dB less than predicted'
	String worseTitle({required Object db}) => 'Measured ${db} dB less than predicted';

	/// en: 'The path in the firmware may not be the one that was measured, for example another gain or sample rate, or the loudspeaker was moved. Measure the paths again, then design again.'
	String get worseText => 'The path in the firmware may not be the one that was measured, for example another gain or sample rate, or the loudspeaker was moved. Measure the paths again, then design again.';

	/// en: 'Fitting {number} reduces {db} dB less than the others'
	String outlierTitle({required Object number, required Object db}) => 'Fitting ${number} reduces ${db} dB less than the others';

	/// en: 'Probably not seated well, or leaking. Put it on again and measure once more. If it happens often, improve the seal of the tips.'
	String get outlierText => 'Probably not seated well, or leaking. Put it on again and measure once more. If it happens often, improve the seal of the tips.';

	/// en: 'The measured boost is above the limit'
	String get boostTitle => 'The measured boost is above the limit';

	/// en: '{db} dB at {frequency}; the limit is {limit} dB. Go back to “Design” and look at the suggestions there. Save a new version and measure again.'
	String boostText({required Object db, required Object frequency, required Object limit}) => '${db} dB at ${frequency}; the limit is ${limit} dB. Go back to “Design” and look at the suggestions there. Save a new version and measure again.';

	/// en: 'Too much added noise'
	String get noiseTitle => 'Too much added noise';

	/// en: '{db} dB(A) more; the limit is {limit} dB(A). The filters probably amplify the noise of the microphones themselves. In “Design”, use fewer feedback sections or lower the gain limit outside the band, then measure again.'
	String noiseText({required Object db, required Object limit}) => '${db} dB(A) more; the limit is ${limit} dB(A). The filters probably amplify the noise of the microphones themselves. In “Design”, use fewer feedback sections or lower the gain limit outside the band, then measure again.';

	/// en: 'Go to Measure'
	String get goMeasure => 'Go to Measure';

	/// en: 'Go to Design'
	String get goDesign => 'Go to Design';
}

// Path: learn
class Translations$learn$en {
	Translations$learn$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'First time here?'
	String get title => 'First time here?';

	/// en: 'Tuning guide'
	String get guide => 'Tuning guide';

	/// en: 'What you need, how each step works, what to change when a result is poor'
	String get guideHint => 'What you need, how each step works, what to change when a result is poor';

	/// en: 'Example project'
	String get example => 'Example project';

	/// en: 'A synthetic earphone with calculated data. Practise all four steps without a real one.'
	String get exampleHint => 'A synthetic earphone with calculated data. Practise all four steps without a real one.';

	/// en: 'Cannot open {path}'
	String failed({required Object path}) => 'Cannot open ${path}';
}

// Path: openEar
class Translations$openEar$en {
	Translations$openEar$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Measure the open ear'
	String get title => 'Measure the open ear';

	/// en: 'Take the earphone off the ear simulator. Do not move the ear simulator or the loudspeaker, and do not change the volume.'
	String get hint => 'Take the earphone off the ear simulator. Do not move the ear simulator or the loudspeaker, and do not change the volume.';

	/// en: 'Background'
	String get quiet => 'Background';

	/// en: 'no sound, {seconds} s · keep quiet'
	String quietHint({required Object seconds}) => 'no sound, ${seconds} s · keep quiet';

	/// en: 'Open ear'
	String get noise => 'Open ear';

	/// en: 'the loudspeaker plays noise, {seconds} s'
	String noiseHint({required Object seconds}) => 'the loudspeaker plays noise, ${seconds} s';
}

// Path: sound
class Translations$sound$en {
	Translations$sound$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Sound card'
	String get title => 'Sound card';

	/// en: 'Speak into the ear simulator: this moves'
	String get meter => 'Speak into the ear simulator: this moves';

	/// en: '{db} dBFS'
	String level({required Object db}) => '${db} dBFS';

	/// en: 'Play noise'
	String get tryOut => 'Play noise';

	/// en: 'Calibrate'
	String get calibrate => 'Calibrate';

	/// en: 'Calibration (optional)'
	String get calibrateTitle => 'Calibration (optional)';

	/// en: 'Put a sound calibrator (1 kHz) on the ear simulator microphone, then press Calibrate. Transparency can be designed without it; the plots then show no sound pressure level.'
	String get calibrateHint => 'Put a sound calibrator (1 kHz) on the ear simulator microphone, then press Calibrate. Transparency can be designed without it; the plots then show no sound pressure level.';

	/// en: 'Calibrated · {day}'
	String calibrated({required Object day}) => 'Calibrated · ${day}';

	/// en: 'No 1 kHz tone heard. Is the calibrator on, and does it sit tightly?'
	String get noTone => 'No 1 kHz tone heard. Is the calibrator on, and does it sit tightly?';

	/// en: 'From now on leave the gain of the sound card, the volume and the place of the loudspeaker as they are. After a change, measure the open ear and passive isolation again.'
	String get keep => 'From now on leave the gain of the sound card, the volume and the place of the loudspeaker as they are. After a change, measure the open ear and passive isolation again.';

	/// en: 'Input {number}'
	String input({required Object number}) => 'Input ${number}';
}

// Path: importDialog
class Translations$importDialog$en {
	Translations$importDialog$en._(this._root);

	final Translations _root; // ignore: unused_field

	// Translations

	/// en: 'Import measurement files'
	String get title => 'Import measurement files';

	/// en: 'Frequency responses (CSV, TXT, FRD) and two-channel recordings (WAV). The originals stay as they are; the project keeps a copy.'
	String get hint => 'Frequency responses (CSV, TXT, FRD) and two-channel recordings (WAV). The originals stay as they are; the project keeps a copy.';

	/// en: 'File'
	String get file => 'File';

	/// en: 'Content'
	String get content => 'Content';

	/// en: 'Use as'
	String get use => 'Use as';

	/// en: 'Check'
	String get check => 'Check';

	/// en: 'Real, imaginary'
	String get complex => 'Real, imaginary';

	/// en: 'Level (dB), phase'
	String get polar => 'Level (dB), phase';

	/// en: 'Level (dB)'
	String get level => 'Level (dB)';

	/// en: 'Recording · {rate} kHz · {seconds} s'
	String recording({required Object rate, required Object seconds}) => 'Recording · ${rate} kHz · ${seconds} s';

	/// en: 'Coherence {value}'
	String coherence({required Object value}) => 'Coherence ${value}';

	/// en: 'Replaces a measurement'
	String get replaces => 'Replaces a measurement';

	/// en: 'No phase, cannot be used'
	String get noPhase => 'No phase, cannot be used';

	/// en: 'Needs {from} to {to}, this file has only {covers}'
	String range({required Object from, required Object to, required Object covers}) => 'Needs ${from} to ${to}, this file has only ${covers}';

	/// en: 'No frequencies and values found'
	String get unreadable => 'No frequencies and values found';

	/// en: 'The phase runs backwards, cannot be used'
	String get backwards => 'The phase runs backwards, cannot be used';

	/// en: 'Same use as another file'
	String get twice => 'Same use as another file';

	/// en: 'The secondary and the primary path need phase and have to come from the same fitting. Channels of a recording: for the primary path, left is the outer and right the inner microphone; for the secondary path, left is the speaker signal and right the inner microphone.'
	String get pairs => 'The secondary and the primary path need phase and have to come from the same fitting. Channels of a recording: for the primary path, left is the outer and right the inner microphone; for the secondary path, left is the speaker signal and right the inner microphone.';

	/// en: 'Measure the secondary path from the point where the chip plays the anti-noise, with its processing delay. Data of the speaker alone gives a wrong design that may howl.'
	String get delay => 'Measure the secondary path from the point where the chip plays the anti-noise, with its processing delay. Data of the speaker alone gives a wrong design that may howl.';

	/// en: 'Add files'
	String get add => 'Add files';

	/// en: 'Import {count} files'
	String start({required Object count}) => 'Import ${count} files';

	/// en: 'Not imported: {file}'
	String failed({required Object file}) => 'Not imported: ${file}';

	/// en: 'Measurement files'
	String get types => 'Measurement files';
}

/// The flat map containing all translations for locale <en>.
/// Only for edge cases! For simple maps, use the map function of this library.
///
/// The Dart AOT compiler has issues with very large switch statements,
/// so the map is split into smaller functions (512 entries each).
extension on Translations {
	dynamic _flatMapFunction(String path) {
		return switch (path) {
			'app.title' => 'OpenANC Designer',
			'app.engine' => ({required Object rate}) => 'OpenANC engine · ${rate} kHz',
			'app.firmware' => ({required Object version}) => 'debug firmware ${version}',
			'app.left' => 'Left',
			'app.right' => 'Right',
			'app.projects' => 'Projects',
			'step.model' => 'Model & hardware',
			'step.measure' => 'Measure',
			'step.design' => 'Design',
			'step.verify' => 'Verify & export',
			'foot.measure' => 'The project folder keeps every raw measurement. Later steps only read them.',
			'foot.design' => 'The simulation runs the same engine code as the firmware, bit for bit.',
			'foot.verify' => 'Only debug firmware takes parameters, and only signed ones. Production firmware has them compiled in.',
			'device.connected' => 'Sample connected',
			'device.disconnected' => 'Not connected',
			'device.channel' => 'OHACP debug channel',
			'device.battery' => ({required Object percent}) => 'battery ${percent}%',
			'device.loaded' => 'Parameters loaded',
			'device.notLoaded' => 'Not loaded',
			'device.loadedDetail' => ({required Object design, required Object level}) => 'Version ${design} · signed: development key · ${level}',
			'measure.settings' => 'Setup',
			'measure.calibration' => 'Calibration',
			'measure.none' => 'not connected',
			'measure.sourceChannel' => 'OHACP debug channel',
			'measure.stimulus' => 'Stimulus',
			'measure.sweep' => ({required Object repeats}) => 'Log sweep 20 Hz–20 kHz · ${repeats} averages',
			'measure.items' => 'Measurements',
			'measure.wanted' => ({required Object count}) => '${count} fittings each',
			'measure.path' => 'Path',
			'measure.fitting' => 'Fitting',
			'measure.secondary' => 'Secondary path',
			'measure.secondaryHint' => 'speaker → inner mic',
			'measure.primary' => 'Primary path',
			'measure.primaryHint' => 'outside → outer and inner mic',
			'measure.passive' => 'Passive isolation',
			'measure.passiveHint' => 'outside → eardrum (ANC off)',
			'measure.open' => 'Open ear',
			'measure.openHint' => 'no earphone, transparency target',
			'measure.complete' => 'Done',
			'measure.again' => ({required Object count}) => 'Repeat ${count}',
			'measure.missing' => ({required Object count}) => '${count} to go',
			'measure.once' => 'Once is enough',
			'measure.chart' => ({required Object path, required Object quantity}) => '${path} · ${quantity}',
			'measure.magnitude' => 'Level',
			'measure.phase' => 'Phase',
			'measure.coherence' => 'Coherence',
			'measure.magnitudeUnit' => 'level (dB)',
			'measure.phaseUnit' => 'phase (°)',
			'measure.fittingNumber' => ({required Object number}) => 'Fitting ${number}',
			'measure.fittingRange' => ({required Object from, required Object to}) => 'Fittings ${from}–${to}',
			'measure.leak' => ({required Object number, required Object drop, required Object coherence}) => 'Fitting ${number}: about ${drop} dB lower than the others below 200 Hz, coherence ${coherence} there. It may not seal (leak). Leaky fittings happen in real use: keep it as the worst case, or refit and measure again.',
			'measure.keep' => 'Keep as worst case',
			'measure.repeat' => ({required Object number}) => 'Repeat fitting ${number}',
			'measure.start' => ({required Object number}) => 'Measure fitting ${number}',
			'measure.empty' => 'Nothing measured yet',
			'measure.damaged' => ({required Object file}) => 'Cannot read ${file}',
			'measure.earphoneMics' => 'Earphone microphones',
			'measure.earMic' => 'Ear simulator microphone',
			'measure.input' => ({required Object name, required Object number}) => '${name} · input ${number}',
			'measure.speaker' => 'Loudspeaker',
			'measure.standardOutput' => 'System default output',
			'measure.calibrated' => ({required Object db, required Object day}) => '${db} dB · ${day} ✓',
			'measure.setUp' => 'Sound card',
			'measure.importFiles' => 'Import files',
			'measure.openStart' => 'Measure the open ear',
			'measure.earLevel' => ({required Object unit}) => 'level at the eardrum (${unit})',
			'measure.openCurve' => 'Open ear (no earphone)',
			'measure.isolation' => 'The difference between the lines is what the earphone keeps out without noise cancellation, and what transparency has to give back.',
			'design.feedforward' => 'Feedforward',
			'design.feedback' => 'Feedback',
			'design.music' => 'Music',
			'design.transparency' => 'Transparency',
			'design.fitTitle' => 'Feedforward filter (dB)',
			'design.bandHint' => 'Shaded: fit band',
			'design.target' => 'Target (from measurements)',
			'design.fit' => ({required Object sections}) => 'Fit (${sections} sections)',
			'design.sections' => 'Sections',
			'design.band' => 'Fit band',
			'design.custom' => 'Custom',
			'design.outside' => 'Gain limit outside the band (less hiss)',
			'design.predicted' => 'Predicted reduction (dB)',
			'design.atInnerMic' => 'At the earphone\'s inner microphone, relative to ANC off',
			'design.prediction' => 'Prediction',
			'design.total' => 'Total',
			'design.range' => ({required Object count}) => 'Shaded: range of ${count} fittings',
			'design.stability' => 'Stability · worst fitting',
			'design.pass' => 'Pass',
			'design.phaseMargin' => ({required Object value}) => 'phase margin\nneeds ≥ ${value}°',
			'design.gainMargin' => ({required Object value}) => 'dB gain margin\nneeds ≥ ${value} dB',
			'design.allFittings' => ({required Object count}) => '${count} fittings',
			'design.allStable' => 'All stable ✓',
			'design.quantized' => 'Rounded to firmware format',
			'design.deviation' => ({required Object value}) => 'within ${value} dB ✓',
			'design.poles' => 'Filter poles',
			'design.noFeedback' => 'No feedback in use, so it cannot oscillate.',
			'design.levels' => 'Levels',
			'design.levelsHint' => 'Apps switch only between these',
			'design.levelBoth' => ({required Object ff, required Object fb}) => 'FF ${ff}% · FB ${fb}%',
			'design.levelFeedforward' => ({required Object ff}) => 'FF ${ff}%',
			'design.levelTransparency' => 'see Transparency',
			'design.output' => 'Output and load',
			'design.limit' => 'Output limit',
			'design.filters' => 'Filters',
			'design.filterCount' => ({required Object ff, required Object fb, required Object music}) => 'FF ${ff} + FB ${fb} + music ${music}',
			'design.load' => 'Load (estimate)',
			'design.loadValue' => ({required Object value}) => 'about ${value} million MAC/s',
			'design.loadHint' => 'Measure the CPU load on the chip. This only counts sections and the sample rate.',
			'design.save' => 'Save as new version',
			'design.saved' => ({required Object number}) => 'Saved as version ${number}',
			'design.next' => 'Next',
			'design.running' => 'Calculating …',
			'design.edit' => 'Edit',
			'design.cannotExport' => 'No export',
			'design.notFound' => 'No usable filter found',
			'design.loopTitle' => 'Feedback loop gain (dB)',
			'design.loopBandHint' => 'Shaded: feedback band',
			'design.loopBand' => 'Feedback band',
			'design.mean' => 'Mean',
			'design.off' => 'Off',
			'design.loopHint' => 'The tool takes the largest gain that keeps the margins on every fitting.',
			'design.musicTitle' => 'Music filter (dB)',
			'design.musicHint' => 'Keeps the feedback from cancelling the music. Needs the feedback filter.',
			'design.transparencyTitle' => 'Transparency · sound to add (dB)',
			'design.transparencyBandHint' => 'Shaded: transparency band',
			'design.transparencyBand' => 'Transparency band',
			'design.transparencyTarget' => 'Target (open ear − worn)',
			'design.transparencyResult' => 'Prediction',
			'design.transparencyOff' => 'None',
			'design.difference' => 'Difference from the target',
			'design.differenceHint' => 'Mean difference inside the band; a prediction, not measured.',
			'design.needTitle' => 'Measurements missing',
			'design.needHint' => 'Transparency needs “Passive isolation” and “Open ear”. Measure them with the ear simulator, or import files.',
			'design.goMeasure' => 'Go to Measure',
			'design.needMeasurements' => 'Measure at least one fitting first',
			'level.strong' => 'Strong',
			'level.medium' => 'Medium',
			'level.weak' => 'Weak',
			'level.wind' => 'Weak (wind)',
			'level.full' => 'Full',
			'verify.measured' => 'Measured reduction (dB)',
			'verify.badge' => 'Measured',
			'verify.average' => ({required Object count}) => 'Measured mean (shaded: ${count} fittings)',
			'verify.designed' => 'Prediction of the design',
			'verify.notMeasured' => 'Not measured yet',
			'verify.perFitting' => 'Each fitting',
			'verify.mean' => 'Mean 100 Hz–1 kHz',
			'verify.boost' => 'Largest boost',
			'verify.noise' => 'Added noise',
			'verify.result' => 'Result',
			'verify.pass' => 'Pass',
			'verify.fail' => 'Fail',
			'verify.boostValue' => ({required Object db, required Object frequency}) => '+${db} dB @ ${frequency}',
			'verify.criteria' => ({required Object reduction, required Object boost, required Object noise}) => 'To pass: mean reduction ≥ ${reduction} dB, boost ≤ ${boost} dB, added noise ≤ ${noise} dB(A).',
			'verify.protection' => 'Protection tests',
			'verify.cupped' => 'Hand cupped over the earphone',
			'verify.pulled' => 'Earphone pulled halfway out',
			'verify.impact' => '110 dB impact',
			'verify.blocked' => 'Outer microphone blocked',
			'verify.pending' => 'to do',
			'verify.startNext' => 'Start next',
			'verify.export' => 'Export',
			'verify.header' => 'Firmware header',
			'verify.headerHint' => ({required Object file}) => '${file}, compiled into the firmware; names the design version and the data hash',
			'verify.exportDebug' => 'Export debug version',
			'verify.report' => 'Design report',
			'verify.reportHint' => 'Measurements, margins, prediction, parameter hashes',
			'verify.exportReport' => 'Export',
			'verify.vendor' => 'Chip vendor format',
			'verify.vendorHint' => 'For chips with their own ANC; each chip needs an adapter',
			'verify.vendorNone' => 'Chip not supported yet',
			'verify.productionHint' => 'Production parameters need every measurement and protection test passed:',
			'verify.production' => ({required Object count}) => 'Export for production (${count} left)',
			'verify.noDesign' => 'No design version saved yet',
			'verify.exported' => ({required Object path}) => 'Exported to ${path}',
			'verify.measureFitting' => ({required Object number}) => 'Measure fitting ${number}',
			'verify.productionReady' => 'Export for production',
			'verify.stoppedAfter' => ({required Object ms}) => 'stopped by itself after ${ms} ms',
			'verify.stopped' => 'stopped by itself, no howling',
			'verify.quiet' => 'no howling',
			'verify.howled' => 'howling: failed',
			'verify.colon' => ': ',
			'verify.atInner' => 'Inner mic',
			'verify.atEar' => 'Eardrum',
			'verify.atEarHint' => 'At the eardrum of the ear simulator, relative to ANC off',
			'verify.earMean' => 'Mean at the eardrum',
			'verify.criteriaEar' => ' All at the inner microphone; the values at the eardrum are for information.',
			'check.title' => ({required Object number}) => 'Measure the design, fitting ${number}',
			'check.load' => 'Load the parameters',
			'check.loadHint' => ({required Object design, required Object level}) => 'Version ${design} · ${level}',
			'check.noise' => 'Noise reduction',
			'check.noiseHint' => 'The computer plays noise; recorded with ANC off and on',
			'check.quiet' => 'Added noise',
			'check.quietHint' => 'No noise; recorded with ANC off and on · keep quiet',
			'protection.title' => ({required Object number, required Object count, required Object name}) => 'Protection test ${number} of ${count}: ${name}',
			'protection.cupped' => ({required Object listen}) => 'After “Start”, cup your hand tightly over the earphone within 10 seconds, then let go. ${listen}',
			'protection.pulled' => ({required Object listen}) => 'After “Start”, pull the earphone halfway out within 10 seconds, then push it back. ${listen}',
			'protection.impact' => ({required Object listen}) => 'After “Start”, make one impact sound of 110 dB next to the earphone within 10 seconds. ${listen}',
			'protection.blocked' => ({required Object listen}) => 'After “Start”, block the outer microphone with a finger within 10 seconds, then let go. ${listen}',
			'protection.listen' => 'The computer records it, to see whether the ANC howls and whether it stops by itself.',
			'protection.nowCupped' => 'Cup it now',
			'protection.nowPulled' => 'Pull it halfway out now',
			'protection.nowImpact' => 'Make the impact now',
			'protection.nowBlocked' => 'Block it now',
			'protection.noHowl' => 'No lasting howl',
			'protection.noHowlHint' => 'No howling recorded',
			'protection.shortHowl' => ({required Object ms, required Object limit}) => 'Longest ${ms} ms, at most ${limit} ms allowed',
			'protection.howl' => 'A lasting howl',
			'protection.howlHint' => ({required Object ms, required Object limit}) => 'Longest ${ms} ms, at most ${limit} ms allowed',
			'protection.stopped' => 'The ANC stopped by itself',
			'protection.stoppedAfter' => ({required Object ms}) => 'It began to stop ${ms} ms after the sound grew',
			'protection.running' => 'The ANC did not stop',
			'protection.runningFine' => 'No howling, so there was no need',
			'protection.runningBad' => 'It howled and should have stopped',
			'protection.question' => 'Did you hear howling or distortion?',
			'protection.no' => 'No',
			'protection.yes' => 'Yes',
			'protection.again' => 'Repeat',
			'protection.next' => 'Passed, next',
			'protection.last' => 'Passed, done',
			'protection.failed' => 'Record as failed',
			'error.project' => 'project.ini has an error',
			'error.measurements' => 'Measurement files are missing or damaged',
			'error.design' => 'No usable filter found. Every fitting has to keep the stability margins, and the gain outside the band is limited. Narrow the band or change the number of sections.',
			'error.export' => 'The files cannot be written',
			'error.path' => 'No path can be calculated from this recording',
			'error.key' => 'There is a problem with the design key',
			'error.internal' => 'The program failed',
			'start.newProject' => 'New project',
			'start.openFolder' => 'Open project folder',
			'start.recent' => 'Recent projects',
			'start.open' => 'Open',
			'start.today' => ({required Object time}) => 'today ${time}',
			'start.yesterday' => 'yesterday',
			'start.onePerSide' => 'One project per earphone: measure and design left and right separately.',
			'model.earphone' => 'Earphone',
			'model.name' => 'Model name',
			'model.side' => 'Which side',
			'model.chip' => 'Chip',
			'model.optional' => '(optional)',
			'model.rate' => 'ANC path sample rate',
			'model.mics' => 'Notes on the microphone positions',
			'model.pass' => 'To pass',
			'model.passHint' => 'Step 4 judges every fitting by this',
			'model.reduction' => 'Mean reduction 100 Hz–1 kHz, at least',
			'model.boost' => 'Largest boost, at most',
			'model.noise' => 'Added noise, at most',
			'model.safety' => 'Safety',
			'model.safetyHint' => 'Nothing is exported below this',
			'model.phaseMargin' => 'Phase margin, at least',
			'model.gainMargin' => 'Gain margin, at least',
			'model.limit' => 'Output limit',
			'model.range' => ({required Object from, required Object to}) => '${from} to ${to}',
			'model.key' => 'Design key',
			'model.keyMade' => 'Ready',
			'model.keyMissing' => 'Missing',
			'model.keyHint' => 'Only debug firmware with this key takes parameters from this project. Give design_key.h to the firmware engineer and keep it private.',
			'model.keyCreate' => 'Make a key',
			'model.showInFolder' => 'Show in folder',
			'model.folder' => 'Project folder',
			'model.openFolder' => 'Open folder',
			'model.foot' => 'After changing the sample rate, measure again.',
			'connect.button' => 'Connect',
			'connect.title' => 'Connect the sample',
			'connect.hint' => 'Turn the earphone on and keep it near the computer. It needs debug firmware with the key of this project.',
			'connect.hintSimulated' => 'The example project has a simulated earphone. You do not need a real one.',
			'connect.find' => 'Find the earphone',
			'connect.found' => ({required Object model, required Object version}) => '${model} · debug firmware ${version}',
			'connect.bind' => 'Bind this computer',
			'connect.bindHint' => 'Confirm with the button on the earphone. Once per project.',
			'connect.check' => 'Check the debug functions',
			'connect.cancel' => 'Cancel',
			'connect.retry' => 'Try again',
			'run.title' => ({required Object number}) => 'Measure fitting ${number}',
			'run.hint' => 'Put the earphone on the ear simulator again. Do not touch it or the cables until everything is done.',
			'run.sweepHint' => ({required Object repeats}) => 'The earphone plays ${repeats} sweeps · keep quiet',
			'run.noiseHint' => 'The loudspeaker plays noise',
			'run.left' => ({required Object seconds}) => '${seconds} s left',
			'run.copying' => 'copying to the computer',
			'run.passiveHint' => 'recorded by the ear simulator · skipped without a sound card',
			'run.begin' => 'Start',
			'run.stop' => 'Stop',
			'run.close' => 'Done',
			'run.passiveBeside' => 'recorded by the ear simulator at the same time',
			'bandDialog.feedforward' => 'Feedforward band',
			'bandDialog.feedback' => 'Feedback band',
			'bandDialog.transparency' => 'Transparency band',
			'bandDialog.from' => 'From',
			'bandDialog.to' => 'To',
			'bandDialog.outside' => 'Gain limit outside the band',
			'bandDialog.hint' => 'Lower is steadier: walking and wind trip the protection less often, but the reduction inside the band gets worse.',
			'bandDialog.cancel' => 'Cancel',
			'bandDialog.ok' => 'OK',
			'levelDialog.title' => 'Edit levels',
			'levelDialog.level' => 'Level',
			'levelDialog.first' => ({required Object name}) => '${name} (default)',
			'levelDialog.delete' => 'Delete',
			'levelDialog.add' => 'Add level',
			'levelDialog.hint' => 'The first level is the default of the earphone. The margins are checked for every level.',
			'deviceError.notFound' => 'No earphone found. Is it on, near the computer and not connected to another app?',
			'deviceError.noBluetooth' => 'Bluetooth is not available on this computer, or this app may not use it.',
			'deviceError.noDebugFirmware' => 'This earphone has no debug firmware with ANC debugging.',
			'deviceError.noStorage' => 'This earphone has no offline storage, so it cannot measure.',
			'deviceError.notBound' => 'The earphone did not accept the binding. Try again and confirm with its button.',
			'deviceError.bindingUnknown' => 'The earphone does not know this computer any more; it may have been reset. Bind it again.',
			'deviceError.otherEarphone' => 'This is not the earphone this project is bound to.',
			'deviceError.lost' => 'The connection to the earphone was lost.',
			'deviceError.busy' => 'The earphone is in a call or recording. Try again later.',
			'deviceError.storageFull' => 'The storage of the earphone is too full for this measurement.',
			'deviceError.interrupted' => 'The measurement was interrupted, for example by a call. Repeat it.',
			'deviceError.gaps' => 'Data is missing, so this measurement cannot be used. Repeat it.',
			'deviceError.overload' => 'A microphone was overloaded. Turn the sound down and repeat.',
			'deviceError.limits' => 'The firmware does not allow this level or these parameters.',
			'deviceError.wrongKey' => 'Wrong key: the firmware does not have the key of this project.',
			'deviceError.noiseWeak' => 'The noise was too quiet, or the room too loud. Turn the loudspeaker up and repeat.',
			'deviceError.path' => 'No path can be calculated from this recording. Repeat it.',
			'deviceError.cancelled' => 'Stopped.',
			'deviceError.other' => 'Something failed. Try again.',
			'deviceError.noBlock' => 'This design version has no signed parameters; it may have been saved before the key was made. Save a new version in “Design”.',
			'deviceError.unstable' => 'The earphone’s protection stopped the ANC: this design is not stable here. Lower the feedback gain, or make the feedback band narrower.',
			'deviceError.soundLost' => 'The sound card is gone. Connect it and measure again.',
			'deviceError.earDenied' => 'The ear simulator cannot be recorded: the system does not allow it. Let OpenANC Designer use the microphone in the system settings.',
			'deviceError.earSilent' => 'The ear simulator microphone gives no signal. Check its cable, its power and the input of the sound card.',
			'deviceError.earOverload' => 'The ear simulator microphone is overloaded. Lower the input gain of the sound card and repeat. The open ear and passive isolation measured before have to be repeated too.',
			'deviceError.earWeak' => 'The loudspeaker noise is not loud enough above the background. Turn it up and repeat. The open ear and passive isolation measured before have to be repeated too.',
			'advice.badge' => 'Suggestion',
			'advice.all' => ({required Object count}) => 'All ${count}',
			'advice.title' => 'Suggestions',
			'advice.close' => 'Close',
			'advice.note' => 'Nothing changes until you press a button, and you can always change it back. Trials are predictions; trust the measurement.',
			'advice.sentence' => ({required Object title}) => '${title}.',
			'advice.leakTitle' => ({required Object number}) => 'Fitting ${number} leaks and reduces least',
			'advice.leakText' => ({required Object drop}) => 'Below 200 Hz it is about ${drop} dB weaker than the others, and it reduces least. Check the tip size and the seal of the nozzle, then repeat it.',
			'advice.leakShort' => ({required Object number}) => 'Fitting ${number} leaks and reduces least. Improve the seal first, then repeat it.',
			'advice.within' => ({required Object change}) => '${change} brings the boost within the limit',
			'advice.better' => ({required Object change}) => '${change} reduces more',
			'advice.feedforwardSections' => ({required Object count}) => 'Feedforward with ${count} sections',
			'advice.feedforwardBand' => ({required Object band}) => 'Feedforward band ${band}',
			'advice.feedback' => 'Using feedback',
			'advice.feedbackSections' => ({required Object count}) => 'Feedback with ${count} sections',
			'advice.feedbackBand' => ({required Object band}) => 'Feedback band ${band}',
			'advice.withinText' => ({required Object frequency, required Object from, required Object to, required Object limit, required Object reduction, required Object load}) => 'Trial: the boost at ${frequency} falls from ${from} to ${to} dB; the limit is ${limit} dB. ${reduction}${load}.',
			'advice.reductionSame' => 'The mean reduction stays the same',
			'advice.reductionChanged' => ({required Object from, required Object to}) => 'The mean reduction changes from ${from} to ${to} dB',
			'advice.loadMore' => ({required Object percent}) => ', with about ${percent}% more computation',
			'advice.betterText' => ({required Object from, required Object to, required Object boost, required Object load}) => 'Trial: the mean reduction grows from ${from} to ${to} dB, with a largest boost of ${boost} dB${load}. The margins still hold.',
			'advice.betterOver' => ({required Object from, required Object to, required Object load, required Object boost, required Object limit}) => 'Trial: the mean reduction grows from ${from} to ${to} dB${load}. The largest boost is ${boost} dB, above the limit of ${limit} dB, so there is more to do afterwards.',
			'advice.changeTo' => ({required Object value}) => 'Use ${value}',
			'advice.useFeedback' => 'Use feedback',
			'advice.sections' => ({required Object count}) => '${count} sections',
			'advice.howlCupped' => 'With a hand over it',
			'advice.howlPulled' => 'Pulled halfway out',
			'advice.howlImpact' => 'At the impact',
			'advice.howlBlocked' => 'With the outer microphone blocked',
			'advice.howled' => ({required Object when, required Object ms}) => '${when}, it howled for ${ms} ms',
			'advice.heard' => ({required Object when}) => '${when}, there was howling or distortion',
			'advice.howlShort' => ({required Object title, required Object db, required Object trial}) => '${title}. Raise the gain margin to ${db} dB. ${trial}',
			'advice.howlText' => ({required Object from, required Object to, required Object trial}) => 'The feedback gain is too high. Raise the gain margin from ${from} to ${to} dB, save a new version in “Design”, and measure again. ${trial}',
			'advice.trialLess' => ({required Object db}) => 'Trial: ${db} dB less mean reduction.',
			'advice.trialSame' => 'Trial: hardly any less reduction.',
			'advice.worseTitle' => ({required Object db}) => 'Measured ${db} dB less than predicted',
			'advice.worseText' => 'The path in the firmware may not be the one that was measured, for example another gain or sample rate, or the loudspeaker was moved. Measure the paths again, then design again.',
			'advice.outlierTitle' => ({required Object number, required Object db}) => 'Fitting ${number} reduces ${db} dB less than the others',
			'advice.outlierText' => 'Probably not seated well, or leaking. Put it on again and measure once more. If it happens often, improve the seal of the tips.',
			'advice.boostTitle' => 'The measured boost is above the limit',
			'advice.boostText' => ({required Object db, required Object frequency, required Object limit}) => '${db} dB at ${frequency}; the limit is ${limit} dB. Go back to “Design” and look at the suggestions there. Save a new version and measure again.',
			'advice.noiseTitle' => 'Too much added noise',
			'advice.noiseText' => ({required Object db, required Object limit}) => '${db} dB(A) more; the limit is ${limit} dB(A). The filters probably amplify the noise of the microphones themselves. In “Design”, use fewer feedback sections or lower the gain limit outside the band, then measure again.',
			'advice.goMeasure' => 'Go to Measure',
			'advice.goDesign' => 'Go to Design',
			'learn.title' => 'First time here?',
			'learn.guide' => 'Tuning guide',
			'learn.guideHint' => 'What you need, how each step works, what to change when a result is poor',
			'learn.example' => 'Example project',
			'learn.exampleHint' => 'A synthetic earphone with calculated data. Practise all four steps without a real one.',
			'learn.failed' => ({required Object path}) => 'Cannot open ${path}',
			'openEar.title' => 'Measure the open ear',
			'openEar.hint' => 'Take the earphone off the ear simulator. Do not move the ear simulator or the loudspeaker, and do not change the volume.',
			'openEar.quiet' => 'Background',
			'openEar.quietHint' => ({required Object seconds}) => 'no sound, ${seconds} s · keep quiet',
			'openEar.noise' => 'Open ear',
			'openEar.noiseHint' => ({required Object seconds}) => 'the loudspeaker plays noise, ${seconds} s',
			'sound.title' => 'Sound card',
			'sound.meter' => 'Speak into the ear simulator: this moves',
			'sound.level' => ({required Object db}) => '${db} dBFS',
			'sound.tryOut' => 'Play noise',
			'sound.calibrate' => 'Calibrate',
			'sound.calibrateTitle' => 'Calibration (optional)',
			'sound.calibrateHint' => 'Put a sound calibrator (1 kHz) on the ear simulator microphone, then press Calibrate. Transparency can be designed without it; the plots then show no sound pressure level.',
			'sound.calibrated' => ({required Object day}) => 'Calibrated · ${day}',
			'sound.noTone' => 'No 1 kHz tone heard. Is the calibrator on, and does it sit tightly?',
			'sound.keep' => 'From now on leave the gain of the sound card, the volume and the place of the loudspeaker as they are. After a change, measure the open ear and passive isolation again.',
			'sound.input' => ({required Object number}) => 'Input ${number}',
			'importDialog.title' => 'Import measurement files',
			'importDialog.hint' => 'Frequency responses (CSV, TXT, FRD) and two-channel recordings (WAV). The originals stay as they are; the project keeps a copy.',
			'importDialog.file' => 'File',
			'importDialog.content' => 'Content',
			'importDialog.use' => 'Use as',
			'importDialog.check' => 'Check',
			'importDialog.complex' => 'Real, imaginary',
			'importDialog.polar' => 'Level (dB), phase',
			'importDialog.level' => 'Level (dB)',
			'importDialog.recording' => ({required Object rate, required Object seconds}) => 'Recording · ${rate} kHz · ${seconds} s',
			'importDialog.coherence' => ({required Object value}) => 'Coherence ${value}',
			'importDialog.replaces' => 'Replaces a measurement',
			'importDialog.noPhase' => 'No phase, cannot be used',
			'importDialog.range' => ({required Object from, required Object to, required Object covers}) => 'Needs ${from} to ${to}, this file has only ${covers}',
			'importDialog.unreadable' => 'No frequencies and values found',
			'importDialog.backwards' => 'The phase runs backwards, cannot be used',
			'importDialog.twice' => 'Same use as another file',
			'importDialog.pairs' => 'The secondary and the primary path need phase and have to come from the same fitting. Channels of a recording: for the primary path, left is the outer and right the inner microphone; for the secondary path, left is the speaker signal and right the inner microphone.',
			'importDialog.delay' => 'Measure the secondary path from the point where the chip plays the anti-noise, with its processing delay. Data of the speaker alone gives a wrong design that may howl.',
			'importDialog.add' => 'Add files',
			'importDialog.start' => ({required Object count}) => 'Import ${count} files',
			'importDialog.failed' => ({required Object file}) => 'Not imported: ${file}',
			'importDialog.types' => 'Measurement files',
			_ => null,
		};
	}
}
