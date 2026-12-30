///
/// Generated file. Do not edit.
///
// coverage:ignore-file
// ignore_for_file: type=lint, unused_import
// dart format off

import 'package:flutter/widgets.dart';
import 'package:intl/intl.dart';
import 'package:slang/generated.dart';
import 'strings.g.dart';

// Path: <root>
class TranslationsZh with BaseTranslations<AppLocale, Translations> implements Translations {
	/// You can call this constructor and build your own translation instance of this locale.
	/// Constructing via the enum [AppLocale.build] is preferred.
	TranslationsZh({Map<String, Node>? overrides, PluralResolver? cardinalResolver, PluralResolver? ordinalResolver, TranslationMetadata<AppLocale, Translations>? meta})
		: assert(overrides == null, 'Set "translation_overrides: true" in order to enable this feature.'),
		  _meta = meta ?? TranslationMetadata(
		    locale: AppLocale.zh,
		    overrides: overrides ?? {},
		    cardinalResolver: cardinalResolver,
		    ordinalResolver: ordinalResolver,
		  ) {
		_meta.setFlatMapFunction(_flatMapFunction);
	}

	/// Metadata for the translations of <zh>.
	final TranslationMetadata<AppLocale, Translations> _meta;
	@override TranslationMetadata<AppLocale, Translations> get $meta => _meta;

	/// Access flat map
	@override dynamic operator[](String key) => _meta.getTranslation(key);

	late final TranslationsZh _root = this; // ignore: unused_field

	@override 
	TranslationsZh $copyWith({TranslationMetadata<AppLocale, Translations>? meta}) => TranslationsZh(meta: meta ?? this.$meta);

	// Translations
	@override late final _Translations$app$zh app = _Translations$app$zh._(_root);
	@override late final _Translations$step$zh step = _Translations$step$zh._(_root);
	@override late final _Translations$foot$zh foot = _Translations$foot$zh._(_root);
	@override late final _Translations$device$zh device = _Translations$device$zh._(_root);
	@override late final _Translations$measure$zh measure = _Translations$measure$zh._(_root);
	@override late final _Translations$design$zh design = _Translations$design$zh._(_root);
	@override late final _Translations$level$zh level = _Translations$level$zh._(_root);
	@override late final _Translations$verify$zh verify = _Translations$verify$zh._(_root);
	@override late final _Translations$check$zh check = _Translations$check$zh._(_root);
	@override late final _Translations$protection$zh protection = _Translations$protection$zh._(_root);
	@override late final _Translations$error$zh error = _Translations$error$zh._(_root);
	@override late final _Translations$start$zh start = _Translations$start$zh._(_root);
	@override late final _Translations$model$zh model = _Translations$model$zh._(_root);
	@override late final _Translations$connect$zh connect = _Translations$connect$zh._(_root);
	@override late final _Translations$run$zh run = _Translations$run$zh._(_root);
	@override late final _Translations$bandDialog$zh bandDialog = _Translations$bandDialog$zh._(_root);
	@override late final _Translations$levelDialog$zh levelDialog = _Translations$levelDialog$zh._(_root);
	@override late final _Translations$deviceError$zh deviceError = _Translations$deviceError$zh._(_root);
	@override late final _Translations$advice$zh advice = _Translations$advice$zh._(_root);
	@override late final _Translations$learn$zh learn = _Translations$learn$zh._(_root);
	@override late final _Translations$openEar$zh openEar = _Translations$openEar$zh._(_root);
	@override late final _Translations$sound$zh sound = _Translations$sound$zh._(_root);
	@override late final _Translations$importDialog$zh importDialog = _Translations$importDialog$zh._(_root);
}

// Path: app
class _Translations$app$zh implements Translations$app$en {
	_Translations$app$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get title => 'OpenANC Designer';
	@override String engine({required Object rate}) => 'OpenANC 引擎 · ${rate} kHz';
	@override String firmware({required Object version}) => '调试固件 ${version}';
	@override String get left => '左耳';
	@override String get right => '右耳';
	@override String get projects => '工程列表';
}

// Path: step
class _Translations$step$zh implements Translations$step$en {
	_Translations$step$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get model => '型号与硬件';
	@override String get measure => '测量';
	@override String get design => '设计';
	@override String get verify => '验证与导出';
}

// Path: foot
class _Translations$foot$zh implements Translations$foot$en {
	_Translations$foot$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get measure => '项目文件夹保存全部原始测量，之后的步骤只读取、不改动。';
	@override String get design => '仿真直接运行固件里的同一份引擎代码，结果和耳机上逐位一致。';
	@override String get verify => '只有调试固件接收参数，而且必须签名。正式固件里的参数只能编译进去。';
}

// Path: device
class _Translations$device$zh implements Translations$device$en {
	_Translations$device$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get connected => '样机已连接';
	@override String get disconnected => '样机未连接';
	@override String get channel => '经 OHACP 调试通道';
	@override String battery({required Object percent}) => '电量 ${percent}%';
	@override String get loaded => '参数已加载';
	@override String get notLoaded => '参数未加载';
	@override String loadedDetail({required Object design, required Object level}) => '设计版本 ${design} · 签名：开发密钥 · 档位 ${level}';
}

// Path: measure
class _Translations$measure$zh implements Translations$measure$en {
	_Translations$measure$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get settings => '测量设置';
	@override String get calibration => '校准';
	@override String get none => '未接入';
	@override String get sourceChannel => 'OHACP 调试通道';
	@override String get stimulus => '激励';
	@override String sweep({required Object repeats}) => '对数扫频 20 Hz–20 kHz · ${repeats} 次平均';
	@override String get items => '测量项';
	@override String wanted({required Object count}) => '每项 ${count} 次佩戴';
	@override String get path => '通路';
	@override String get fitting => '佩戴';
	@override String get secondary => '次级通路';
	@override String get secondaryHint => '喇叭 → 误差麦';
	@override String get primary => '主通路';
	@override String get primaryHint => '外部声 → 参考麦、误差麦';
	@override String get passive => '被动隔音';
	@override String get passiveHint => '外部声 → 耳膜（ANC 关）';
	@override String get open => '开放耳';
	@override String get openHint => '不戴耳机，通透的目标';
	@override String get complete => '完成';
	@override String again({required Object count}) => '${count} 次待重测';
	@override String missing({required Object count}) => '还差 ${count} 次';
	@override String get once => '1 次即可';
	@override String chart({required Object path, required Object quantity}) => '${path} · ${quantity}';
	@override String get magnitude => '幅度';
	@override String get phase => '相位';
	@override String get coherence => '相干性';
	@override String get magnitudeUnit => '幅度（dB）';
	@override String get phaseUnit => '相位（°）';
	@override String fittingNumber({required Object number}) => '佩戴 ${number}';
	@override String fittingRange({required Object from, required Object to}) => '佩戴 ${from}–${to}';
	@override String leak({required Object number, required Object drop, required Object coherence}) => '佩戴 ${number}：200 Hz 以下比其他几次低约 ${drop} dB，低频相干性 ${coherence}，可能没戴紧（漏气）。漏气的佩戴也是真实使用的一部分，可以保留作为“最差情况”，也可以重新佩戴后重测。';
	@override String get keep => '保留为最差情况';
	@override String repeat({required Object number}) => '重测佩戴 ${number}';
	@override String start({required Object number}) => '开始测量佩戴 ${number}';
	@override String get empty => '还没有测量';
	@override String damaged({required Object file}) => '文件读不出来：${file}';
	@override String get earphoneMics => '耳机麦克风';
	@override String get earMic => '人工耳麦克风';
	@override String input({required Object name, required Object number}) => '${name} · 输入 ${number}';
	@override String get speaker => '外部音箱';
	@override String get standardOutput => '系统默认输出';
	@override String calibrated({required Object db, required Object day}) => '${db} dB · ${day} ✓';
	@override String get setUp => '设置声卡';
	@override String get importFiles => '导入文件';
	@override String get openStart => '测量开放耳';
	@override String earLevel({required Object unit}) => '耳膜处的声级（${unit}）';
	@override String get openCurve => '开放耳（不戴耳机）';
	@override String get isolation => '两条线的差，就是耳机不开降噪时挡住的声音，也是通透要补回的声音。';
}

// Path: design
class _Translations$design$zh implements Translations$design$en {
	_Translations$design$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get feedforward => '前馈';
	@override String get feedback => '反馈';
	@override String get music => '音乐补偿';
	@override String get transparency => '通透';
	@override String get fitTitle => '前馈滤波器 · 目标与拟合（dB）';
	@override String get bandHint => '浅蓝区域：拟合频段';
	@override String get target => '目标（由测量算出）';
	@override String fit({required Object sections}) => '拟合结果（${sections} 级）';
	@override String get sections => '级数';
	@override String get band => '拟合频段';
	@override String get custom => '自定义';
	@override String get outside => '频段外增益上限（避免放大底噪）';
	@override String get predicted => '预测降噪（dB）';
	@override String get atInnerMic => '耳机内侧麦克风处，相对 ANC 关';
	@override String get prediction => '预测，不是实测';
	@override String get total => '合计';
	@override String range({required Object count}) => '浅色带：${count} 次佩戴的范围';
	@override String get stability => '稳定性 · 最差佩戴';
	@override String get pass => '通过';
	@override String phaseMargin({required Object value}) => '相位裕量\n要求 ≥ ${value}°';
	@override String gainMargin({required Object value}) => 'dB 增益裕量\n要求 ≥ ${value} dB';
	@override String allFittings({required Object count}) => '${count} 次佩戴';
	@override String get allStable => '全部稳定 ✓';
	@override String get quantized => '系数量化到固件格式';
	@override String deviation({required Object value}) => '偏差 < ${value} dB ✓';
	@override String get poles => '滤波器极点';
	@override String get noFeedback => '没有用反馈，不会自激。';
	@override String get levels => '档位';
	@override String get levelsHint => 'App 只能在这些档位之间切换';
	@override String levelBoth({required Object ff, required Object fb}) => '前馈 ${ff}% · 反馈 ${fb}%';
	@override String levelFeedforward({required Object ff}) => '前馈 ${ff}%';
	@override String get levelTransparency => '见“通透”页';
	@override String get output => '输出与运算量';
	@override String get limit => '输出限幅';
	@override String get filters => '滤波器';
	@override String filterCount({required Object ff, required Object fb, required Object music}) => '前馈 ${ff} + 反馈 ${fb} + 音乐 ${music} 级';
	@override String get load => '运算量（估算）';
	@override String loadValue({required Object value}) => '约 ${value} 万次乘加 / 秒';
	@override String get loadHint => 'CPU 占用要在芯片上实测，这里只按级数和采样率估算。';
	@override String get save => '另存为新版本';
	@override String saved({required Object number}) => '已存为版本 ${number}';
	@override String get next => '下一步';
	@override String get running => '正在计算……';
	@override String get edit => '编辑';
	@override String get cannotExport => '不能导出';
	@override String get notFound => '没有找到可用的滤波器';
	@override String get loopTitle => '反馈环路增益（dB）';
	@override String get loopBandHint => '浅蓝区域：反馈频段';
	@override String get loopBand => '反馈频段';
	@override String get mean => '平均';
	@override String get off => '不用';
	@override String get loopHint => '工具在每一次佩戴都满足裕量的前提下，自动取最大的增益。';
	@override String get musicTitle => '音乐补偿滤波器 · 目标与拟合（dB）';
	@override String get musicHint => '让反馈不去抵消耳机自己播放的音乐。要先用反馈。';
	@override String get transparencyTitle => '通透 · 需要补回的声音（dB）';
	@override String get transparencyBandHint => '浅蓝区域：通透频段';
	@override String get transparencyBand => '通透频段';
	@override String get transparencyTarget => '目标（不戴耳机 − 戴着耳机）';
	@override String get transparencyResult => '预测结果';
	@override String get transparencyOff => '不做';
	@override String get difference => '与目标的偏差';
	@override String get differenceHint => '频段内的平均偏差，是预测，不是实测。';
	@override String get needTitle => '还缺测量';
	@override String get needHint => '通透要用“被动隔音”和“开放耳”两项。请接上人工耳声卡测量，或导入文件。';
	@override String get goMeasure => '去测量';
	@override String get needMeasurements => '先完成至少一次佩戴的测量';
}

// Path: level
class _Translations$level$zh implements Translations$level$en {
	_Translations$level$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get strong => '强';
	@override String get medium => '中';
	@override String get weak => '弱';
	@override String get wind => '弱（风噪环境）';
	@override String get full => '全开';
}

// Path: verify
class _Translations$verify$zh implements Translations$verify$en {
	_Translations$verify$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get measured => '实测降噪（dB）';
	@override String get badge => '实测';
	@override String average({required Object count}) => '实测平均（浅色带：${count} 次佩戴）';
	@override String get designed => '设计时的预测';
	@override String get notMeasured => '还没有实测';
	@override String get perFitting => '逐次佩戴';
	@override String get mean => '100 Hz–1 kHz 平均';
	@override String get boost => '最大抬升';
	@override String get noise => '底噪增加';
	@override String get result => '结果';
	@override String get pass => '通过';
	@override String get fail => '不通过';
	@override String boostValue({required Object db, required Object frequency}) => '+${db} dB @ ${frequency}';
	@override String criteria({required Object reduction, required Object boost, required Object noise}) => '通过标准：平均降噪 ≥ ${reduction} dB，抬升 ≤ ${boost} dB，底噪增加 ≤ ${noise} dB(A)。';
	@override String get protection => '保护测试';
	@override String get cupped => '手掌捂紧耳机';
	@override String get pulled => '耳机拔出一半';
	@override String get impact => '110 dB 冲击声';
	@override String get blocked => '堵住参考麦克风';
	@override String get pending => '待测';
	@override String get startNext => '开始下一项';
	@override String get export => '导出';
	@override String get header => '固件参数头文件';
	@override String headerHint({required Object file}) => '${file}，编译进固件；含设计版本和数据哈希';
	@override String get exportDebug => '导出调试版';
	@override String get report => '设计报告';
	@override String get reportHint => '测量、裕量、预测、参数哈希，归档用';
	@override String get exportReport => '导出';
	@override String get vendor => '芯片厂商格式';
	@override String get vendorHint => '芯片自带 ANC 时用；需要对应芯片的适配';
	@override String get vendorNone => '暂不支持此芯片';
	@override String get productionHint => '量产版参数要全部实测项和保护测试都通过：';
	@override String production({required Object count}) => '导出量产版（还差 ${count} 项）';
	@override String get noDesign => '还没有存过设计版本';
	@override String exported({required Object path}) => '已导出到 ${path}';
	@override String measureFitting({required Object number}) => '实测佩戴 ${number}';
	@override String get productionReady => '导出量产版';
	@override String stoppedAfter({required Object ms}) => '自动停下，用时 ${ms} ms';
	@override String get stopped => '自动停下，无啸叫';
	@override String get quiet => '无啸叫';
	@override String get howled => '有啸叫，不通过';
	@override String get colon => '：';
	@override String get atInner => '内侧麦克风处';
	@override String get atEar => '耳膜处';
	@override String get atEarHint => '人工耳的耳膜处，相对 ANC 关';
	@override String get earMean => '耳膜处平均';
	@override String get criteriaEar => '都按内侧麦克风判断。耳膜处的数值供参考。';
}

// Path: check
class _Translations$check$zh implements Translations$check$en {
	_Translations$check$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String title({required Object number}) => '实测佩戴 ${number}';
	@override String get load => '装入参数';
	@override String loadHint({required Object design, required Object level}) => '设计版本 ${design} · 档位 ${level}';
	@override String get noise => '降噪效果';
	@override String get noiseHint => '电脑放噪声，降噪关、开各录一次';
	@override String get quiet => '底噪';
	@override String get quietHint => '不放噪声，降噪关、开各录一次 · 保持安静';
}

// Path: protection
class _Translations$protection$zh implements Translations$protection$en {
	_Translations$protection$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String title({required Object number, required Object count, required Object name}) => '保护测试 ${number} / ${count}：${name}';
	@override String cupped({required Object listen}) => '点“开始”后，在 10 秒内用手掌捂紧耳机，再松开。${listen}';
	@override String pulled({required Object listen}) => '点“开始”后，在 10 秒内把耳机拔出一半，再推回去。${listen}';
	@override String impact({required Object listen}) => '点“开始”后，在 10 秒内让耳机旁边响一声 110 dB 的冲击声。${listen}';
	@override String blocked({required Object listen}) => '点“开始”后，在 10 秒内用手指堵住耳机外侧的麦克风，再松开。${listen}';
	@override String get listen => '电脑会录下这段声音，看降噪有没有啸叫、有没有自动停下。';
	@override String get nowCupped => '请现在捂紧';
	@override String get nowPulled => '请现在拔出一半';
	@override String get nowImpact => '请现在放冲击声';
	@override String get nowBlocked => '请现在堵住';
	@override String get noHowl => '没有持续的啸叫';
	@override String get noHowlHint => '没有录到啸叫';
	@override String shortHowl({required Object ms, required Object limit}) => '最长一次 ${ms} ms，不超过 ${limit} ms';
	@override String get howl => '有持续的啸叫';
	@override String howlHint({required Object ms, required Object limit}) => '最长一次 ${ms} ms，超过 ${limit} ms';
	@override String get stopped => '降噪自动停下';
	@override String stoppedAfter({required Object ms}) => '声音变大后 ${ms} ms 开始停';
	@override String get running => '降噪没有停下';
	@override String get runningFine => '没有啸叫，不需要停';
	@override String get runningBad => '有啸叫，应该停下';
	@override String get question => '你在现场听到啸叫或破音了吗？';
	@override String get no => '没有';
	@override String get yes => '有';
	@override String get again => '重测';
	@override String get next => '通过，下一项';
	@override String get last => '通过，完成';
	@override String get failed => '记为不通过';
}

// Path: error
class _Translations$error$zh implements Translations$error$en {
	_Translations$error$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get project => 'project.ini 有错误';
	@override String get measurements => '测量文件不全或有损坏';
	@override String get design => '没有找到可用的滤波器。每次佩戴都要满足稳定裕量，频段外的增益也不能超限。请缩小频段，或改变级数。';
	@override String get export => '文件写不进去';
	@override String get path => '这段录音算不出通路';
	@override String get key => '调试密钥有问题';
	@override String get internal => '程序出错';
}

// Path: start
class _Translations$start$zh implements Translations$start$en {
	_Translations$start$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get newProject => '新建工程';
	@override String get openFolder => '打开工程文件夹';
	@override String get recent => '最近的工程';
	@override String get open => '打开';
	@override String today({required Object time}) => '今天 ${time}';
	@override String get yesterday => '昨天';
	@override String get onePerSide => '一只耳机一个工程：左右耳分开测量、分开设计。';
}

// Path: model
class _Translations$model$zh implements Translations$model$en {
	_Translations$model$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get earphone => '耳机';
	@override String get name => '型号名称';
	@override String get side => '哪只耳机';
	@override String get chip => '芯片';
	@override String get optional => '（可不填）';
	@override String get rate => '降噪通路采样率';
	@override String get mics => '麦克风位置备注';
	@override String get pass => '通过标准';
	@override String get passHint => '第 4 步按它判断每次佩戴是否通过';
	@override String get reduction => '100 Hz–1 kHz 平均降噪，至少';
	@override String get boost => '最大抬升，不超过';
	@override String get noise => '底噪增加，不超过';
	@override String get safety => '安全要求';
	@override String get safetyHint => '达不到就不能导出';
	@override String get phaseMargin => '相位裕量，至少';
	@override String get gainMargin => '增益裕量，至少';
	@override String get limit => '输出限幅';
	@override String range({required Object from, required Object to}) => '${from} 到 ${to}';
	@override String get key => '调试密钥';
	@override String get keyMade => '已生成';
	@override String get keyMissing => '没有';
	@override String get keyHint => '只有编进这把密钥的调试固件，才接受本工程下发的参数。请把 design_key.h 交给固件工程师，不要公开。';
	@override String get keyCreate => '生成密钥';
	@override String get showInFolder => '在文件夹中显示';
	@override String get folder => '工程文件夹';
	@override String get openFolder => '打开文件夹';
	@override String get foot => '改了采样率，要重新测量。';
}

// Path: connect
class _Translations$connect$zh implements Translations$connect$en {
	_Translations$connect$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get button => '连接样机';
	@override String get title => '连接样机';
	@override String get hint => '请打开耳机，放在电脑旁边。样机要刷调试固件，并编进本工程的密钥。';
	@override String get hintSimulated => '示例工程接的是模拟耳机，不用真耳机。';
	@override String get find => '找到耳机';
	@override String found({required Object model, required Object version}) => '${model} · 调试固件 ${version}';
	@override String get bind => '绑定这台电脑';
	@override String get bindHint => '请在耳机上按键确认。每个工程只需要一次。';
	@override String get check => '检查调试功能';
	@override String get cancel => '取消';
	@override String get retry => '重试';
}

// Path: run
class _Translations$run$zh implements Translations$run$en {
	_Translations$run$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String title({required Object number}) => '测量佩戴 ${number}';
	@override String get hint => '把耳机重新戴到人工耳上。测完之前不要碰耳机，也不要动线。';
	@override String sweepHint({required Object repeats}) => '耳机播放扫频，${repeats} 次 · 保持安静';
	@override String get noiseHint => '外部音箱放噪声';
	@override String left({required Object seconds}) => '剩 ${seconds} 秒';
	@override String get copying => '传回电脑';
	@override String get passiveHint => '人工耳录音 · 没有接声卡时跳过';
	@override String get begin => '开始';
	@override String get stop => '停止';
	@override String get close => '完成';
	@override String get passiveBeside => '人工耳同时录音';
}

// Path: bandDialog
class _Translations$bandDialog$zh implements Translations$bandDialog$en {
	_Translations$bandDialog$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get feedforward => '前馈频段';
	@override String get feedback => '反馈频段';
	@override String get transparency => '通透频段';
	@override String get from => '从';
	@override String get to => '到';
	@override String get outside => '频段外增益上限';
	@override String get hint => '越小越稳，走路和风声不容易触发保护；但频段内的降噪会变差。';
	@override String get cancel => '取消';
	@override String get ok => '确定';
}

// Path: levelDialog
class _Translations$levelDialog$zh implements Translations$levelDialog$en {
	_Translations$levelDialog$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get title => '编辑档位';
	@override String get level => '档位';
	@override String first({required Object name}) => '${name}（默认）';
	@override String get delete => '删除';
	@override String get add => '添加档位';
	@override String get hint => '第一档是耳机的默认档。每一档都会单独检查稳定裕量。';
}

// Path: deviceError
class _Translations$deviceError$zh implements Translations$deviceError$en {
	_Translations$deviceError$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get notFound => '没有找到耳机。请确认耳机已开机、放在电脑旁边，并且没有连着其他 App。';
	@override String get noBluetooth => '这台电脑不能用蓝牙，或者没有给本 App 蓝牙权限。';
	@override String get noDebugFirmware => '这只耳机不是带降噪调试的调试固件。';
	@override String get noStorage => '这只耳机没有离线存储，不能测量。';
	@override String get notBound => '耳机没有接受绑定。请重试，并在耳机上按键确认。';
	@override String get bindingUnknown => '耳机不认识这台电脑了，可能恢复过出厂设置。请重新绑定。';
	@override String get otherEarphone => '这不是本工程绑定的那只耳机。';
	@override String get lost => '和耳机的连接断了。';
	@override String get busy => '耳机正在通话或录音，请稍后再试。';
	@override String get storageFull => '耳机的存储快满了，放不下这次测量。';
	@override String get interrupted => '测量被打断了，例如来了电话。请重测。';
	@override String get gaps => '有数据丢失，这次测量不能用。请重测。';
	@override String get overload => '麦克风过载了。请把声音调小再测。';
	@override String get limits => '固件不允许这样的音量或参数。';
	@override String get wrongKey => '密钥不对：样机的固件没有编进本工程的密钥。';
	@override String get noiseWeak => '噪声太小，或者环境太吵。请调大音箱音量再测。';
	@override String get path => '这段录音算不出通路，请重测。';
	@override String get cancelled => '已停止。';
	@override String get other => '出错了，请重试。';
	@override String get noBlock => '这个设计版本没有签名的参数，可能是在生成密钥之前存的。请回到“设计”，另存为新版本。';
	@override String get unstable => '耳机的保护停掉了降噪：这个设计在这里不稳定。请减小反馈增益，或缩小反馈频段。';
	@override String get soundLost => '声卡断开了。请接好再重测。';
	@override String get earDenied => '没有麦克风权限，录不到人工耳。请在系统设置里允许 OpenANC Designer 使用麦克风。';
	@override String get earSilent => '人工耳麦克风没有声音。请检查接线、供电和声卡的输入。';
	@override String get earOverload => '人工耳麦克风过载了。请调小声卡的输入增益，再重测。之前测的“开放耳”和“被动隔音”也要重测。';
	@override String get earWeak => '外部噪声不够响，被环境声盖住了一部分。请调大音箱，再重测。之前测的“开放耳”和“被动隔音”也要重测。';
}

// Path: advice
class _Translations$advice$zh implements Translations$advice$en {
	_Translations$advice$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get badge => '建议';
	@override String all({required Object count}) => '全部 ${count} 条';
	@override String get title => '建议';
	@override String get close => '关闭';
	@override String get note => 'App 不会自己改，点了按钮才改，也可以随时改回来。试算是预测，请以实测为准。';
	@override String sentence({required Object title}) => '${title}。';
	@override String leakTitle({required Object number}) => '佩戴 ${number} 漏气，降噪最少';
	@override String leakText({required Object drop}) => '200 Hz 以下比其他几次低约 ${drop} dB，降噪也最少。先检查耳塞大小和出声孔的密封，再重测。';
	@override String leakShort({required Object number}) => '佩戴 ${number} 漏气，降噪最少。先改善耳塞的密封，再重测这一次。';
	@override String within({required Object change}) => '${change}，抬升就能达标';
	@override String better({required Object change}) => '${change}，降噪更好';
	@override String feedforwardSections({required Object count}) => '前馈改成 ${count} 级';
	@override String feedforwardBand({required Object band}) => '前馈频段改成 ${band}';
	@override String get feedback => '用上反馈';
	@override String feedbackSections({required Object count}) => '反馈改成 ${count} 级';
	@override String feedbackBand({required Object band}) => '反馈频段改成 ${band}';
	@override String withinText({required Object frequency, required Object from, required Object to, required Object limit, required Object reduction, required Object load}) => '试算：${frequency} 的抬升从 ${from} dB 降到 ${to} dB，标准是不超过 ${limit} dB。${reduction}${load}。';
	@override String get reductionSame => '平均降噪不变';
	@override String reductionChanged({required Object from, required Object to}) => '平均降噪从 ${from} dB 变为 ${to} dB';
	@override String loadMore({required Object percent}) => '，运算量增加约 ${percent}%';
	@override String betterText({required Object from, required Object to, required Object boost, required Object load}) => '试算：平均降噪从 ${from} dB 增加到 ${to} dB，最大抬升 ${boost} dB${load}。稳定裕量仍然达标。';
	@override String betterOver({required Object from, required Object to, required Object load, required Object boost, required Object limit}) => '试算：平均降噪从 ${from} dB 增加到 ${to} dB${load}。最大抬升 ${boost} dB，超过标准 ${limit} dB，改完还要接着调。';
	@override String changeTo({required Object value}) => '改成 ${value}';
	@override String get useFeedback => '用上反馈';
	@override String sections({required Object count}) => '${count} 级';
	@override String get howlCupped => '捂紧耳机时';
	@override String get howlPulled => '耳机拔出一半时';
	@override String get howlImpact => '响冲击声时';
	@override String get howlBlocked => '堵住外侧麦克风时';
	@override String howled({required Object when, required Object ms}) => '${when}啸叫了 ${ms} ms';
	@override String heard({required Object when}) => '${when}听到了啸叫或破音';
	@override String howlShort({required Object title, required Object db, required Object trial}) => '${title}。请把增益裕量提高到 ${db} dB。${trial}';
	@override String howlText({required Object from, required Object to, required Object trial}) => '反馈增益太高。把增益裕量从 ${from} dB 提高到 ${to} dB，再到“设计”另存为新版本，重新实测。${trial}';
	@override String trialLess({required Object db}) => '试算：平均降噪会少 ${db} dB。';
	@override String get trialSame => '试算：平均降噪几乎不变。';
	@override String worseTitle({required Object db}) => '实测比预测少 ${db} dB';
	@override String get worseText => '固件的降噪通路可能和测量时不一样，例如增益或采样率改过，也可能是音箱挪了位置。请重新测量通路，再设计。';
	@override String outlierTitle({required Object number, required Object db}) => '佩戴 ${number} 比其他几次少 ${db} dB';
	@override String get outlierText => '多半是没戴好或漏气。请重新戴好，再测一次。经常这样，就要改善耳塞的密封。';
	@override String get boostTitle => '实测抬升超标';
	@override String boostText({required Object frequency, required Object db, required Object limit}) => '${frequency} 抬升了 ${db} dB，标准是不超过 ${limit} dB。请回到“设计”，看那里的建议。改完另存为新版本，再实测。';
	@override String get noiseTitle => '底噪增加太多';
	@override String noiseText({required Object db, required Object limit}) => '增加了 ${db} dB(A)，标准是不超过 ${limit} dB(A)。多半是滤波器放大了麦克风自己的噪声。请回到“设计”，减少反馈级数，或调小频段外增益上限，再实测。';
	@override String get goMeasure => '去测量';
	@override String get goDesign => '去设计';
}

// Path: learn
class _Translations$learn$zh implements Translations$learn$en {
	_Translations$learn$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get title => '第一次用？';
	@override String get guide => '调试指南';
	@override String get guideHint => '要准备什么、每一步怎么做、效果不好时改哪里';
	@override String get example => '示例工程';
	@override String get exampleHint => '合成的耳机，数据都是算出来的。不用真耳机，就能把四步练一遍。';
	@override String failed({required Object path}) => '打不开：${path}';
}

// Path: openEar
class _Translations$openEar$zh implements Translations$openEar$en {
	_Translations$openEar$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get title => '测量开放耳';
	@override String get hint => '把耳机从人工耳上取下来。不要动人工耳和音箱，音量也不要改。';
	@override String get quiet => '环境声';
	@override String quietHint({required Object seconds}) => '不放声音，录 ${seconds} 秒 · 保持安静';
	@override String get noise => '开放耳';
	@override String noiseHint({required Object seconds}) => '外部音箱放噪声，${seconds} 秒';
}

// Path: sound
class _Translations$sound$zh implements Translations$sound$en {
	_Translations$sound$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get title => '设置声卡';
	@override String get meter => '对着人工耳说话，这里会跳动';
	@override String level({required Object db}) => '${db} dBFS';
	@override String get tryOut => '放噪声试听';
	@override String get calibrate => '校准';
	@override String get calibrateTitle => '校准（可以不做）';
	@override String get calibrateHint => '把声校准器（1 kHz）套在人工耳麦克风上，再点“校准”。不校准也能设计通透，只是图上看不到声压级。';
	@override String calibrated({required Object day}) => '已校准 · ${day}';
	@override String get noTone => '没有听到 1 kHz 的校准音。请检查声校准器有没有打开、套好。';
	@override String get keep => '设好以后，不要再动声卡增益、音箱音量和音箱位置。动过，就要重测“开放耳”和“被动隔音”。';
	@override String input({required Object number}) => '输入 ${number}';
}

// Path: importDialog
class _Translations$importDialog$zh implements Translations$importDialog$en {
	_Translations$importDialog$zh._(this._root);

	final TranslationsZh _root; // ignore: unused_field

	// Translations
	@override String get title => '导入测量文件';
	@override String get hint => '可以导入频率响应（CSV、TXT、FRD）和双声道录音（WAV）。原文件不会改动，工程里会留一份副本。';
	@override String get file => '文件';
	@override String get content => '内容';
	@override String get use => '用作';
	@override String get check => '检查';
	@override String get complex => '实部、虚部';
	@override String get polar => '幅度（dB）、相位';
	@override String get level => '幅度（dB）';
	@override String recording({required Object rate, required Object seconds}) => '录音 · ${rate} kHz · ${seconds} 秒';
	@override String coherence({required Object value}) => '相干性 ${value}';
	@override String get replaces => '会替换现有的测量';
	@override String get noPhase => '没有相位，不能用';
	@override String range({required Object from, required Object to, required Object covers}) => '要从 ${from} 到 ${to}，这个文件只有 ${covers}';
	@override String get unreadable => '读不出频率和数值';
	@override String get backwards => '相位方向反了，不能用';
	@override String get twice => '和另一个文件重复';
	@override String get pairs => '次级通路和主通路要有相位，并且来自同一次佩戴。录音的左、右声道：主通路是外侧、内侧麦克风；次级通路是喇叭信号、内侧麦克风。';
	@override String get delay => '次级通路要从芯片播放反噪声的位置测起，包含芯片的处理延迟。只测喇叭得到的数据，设计出来不准，还可能啸叫。';
	@override String get add => '添加文件';
	@override String start({required Object count}) => '导入 ${count} 个文件';
	@override String failed({required Object file}) => '没能导入：${file}';
	@override String get types => '测量文件';
}

/// The flat map containing all translations for locale <zh>.
/// Only for edge cases! For simple maps, use the map function of this library.
///
/// The Dart AOT compiler has issues with very large switch statements,
/// so the map is split into smaller functions (512 entries each).
extension on TranslationsZh {
	dynamic _flatMapFunction(String path) {
		return switch (path) {
			'app.title' => 'OpenANC Designer',
			'app.engine' => ({required Object rate}) => 'OpenANC 引擎 · ${rate} kHz',
			'app.firmware' => ({required Object version}) => '调试固件 ${version}',
			'app.left' => '左耳',
			'app.right' => '右耳',
			'app.projects' => '工程列表',
			'step.model' => '型号与硬件',
			'step.measure' => '测量',
			'step.design' => '设计',
			'step.verify' => '验证与导出',
			'foot.measure' => '项目文件夹保存全部原始测量，之后的步骤只读取、不改动。',
			'foot.design' => '仿真直接运行固件里的同一份引擎代码，结果和耳机上逐位一致。',
			'foot.verify' => '只有调试固件接收参数，而且必须签名。正式固件里的参数只能编译进去。',
			'device.connected' => '样机已连接',
			'device.disconnected' => '样机未连接',
			'device.channel' => '经 OHACP 调试通道',
			'device.battery' => ({required Object percent}) => '电量 ${percent}%',
			'device.loaded' => '参数已加载',
			'device.notLoaded' => '参数未加载',
			'device.loadedDetail' => ({required Object design, required Object level}) => '设计版本 ${design} · 签名：开发密钥 · 档位 ${level}',
			'measure.settings' => '测量设置',
			'measure.calibration' => '校准',
			'measure.none' => '未接入',
			'measure.sourceChannel' => 'OHACP 调试通道',
			'measure.stimulus' => '激励',
			'measure.sweep' => ({required Object repeats}) => '对数扫频 20 Hz–20 kHz · ${repeats} 次平均',
			'measure.items' => '测量项',
			'measure.wanted' => ({required Object count}) => '每项 ${count} 次佩戴',
			'measure.path' => '通路',
			'measure.fitting' => '佩戴',
			'measure.secondary' => '次级通路',
			'measure.secondaryHint' => '喇叭 → 误差麦',
			'measure.primary' => '主通路',
			'measure.primaryHint' => '外部声 → 参考麦、误差麦',
			'measure.passive' => '被动隔音',
			'measure.passiveHint' => '外部声 → 耳膜（ANC 关）',
			'measure.open' => '开放耳',
			'measure.openHint' => '不戴耳机，通透的目标',
			'measure.complete' => '完成',
			'measure.again' => ({required Object count}) => '${count} 次待重测',
			'measure.missing' => ({required Object count}) => '还差 ${count} 次',
			'measure.once' => '1 次即可',
			'measure.chart' => ({required Object path, required Object quantity}) => '${path} · ${quantity}',
			'measure.magnitude' => '幅度',
			'measure.phase' => '相位',
			'measure.coherence' => '相干性',
			'measure.magnitudeUnit' => '幅度（dB）',
			'measure.phaseUnit' => '相位（°）',
			'measure.fittingNumber' => ({required Object number}) => '佩戴 ${number}',
			'measure.fittingRange' => ({required Object from, required Object to}) => '佩戴 ${from}–${to}',
			'measure.leak' => ({required Object number, required Object drop, required Object coherence}) => '佩戴 ${number}：200 Hz 以下比其他几次低约 ${drop} dB，低频相干性 ${coherence}，可能没戴紧（漏气）。漏气的佩戴也是真实使用的一部分，可以保留作为“最差情况”，也可以重新佩戴后重测。',
			'measure.keep' => '保留为最差情况',
			'measure.repeat' => ({required Object number}) => '重测佩戴 ${number}',
			'measure.start' => ({required Object number}) => '开始测量佩戴 ${number}',
			'measure.empty' => '还没有测量',
			'measure.damaged' => ({required Object file}) => '文件读不出来：${file}',
			'measure.earphoneMics' => '耳机麦克风',
			'measure.earMic' => '人工耳麦克风',
			'measure.input' => ({required Object name, required Object number}) => '${name} · 输入 ${number}',
			'measure.speaker' => '外部音箱',
			'measure.standardOutput' => '系统默认输出',
			'measure.calibrated' => ({required Object db, required Object day}) => '${db} dB · ${day} ✓',
			'measure.setUp' => '设置声卡',
			'measure.importFiles' => '导入文件',
			'measure.openStart' => '测量开放耳',
			'measure.earLevel' => ({required Object unit}) => '耳膜处的声级（${unit}）',
			'measure.openCurve' => '开放耳（不戴耳机）',
			'measure.isolation' => '两条线的差，就是耳机不开降噪时挡住的声音，也是通透要补回的声音。',
			'design.feedforward' => '前馈',
			'design.feedback' => '反馈',
			'design.music' => '音乐补偿',
			'design.transparency' => '通透',
			'design.fitTitle' => '前馈滤波器 · 目标与拟合（dB）',
			'design.bandHint' => '浅蓝区域：拟合频段',
			'design.target' => '目标（由测量算出）',
			'design.fit' => ({required Object sections}) => '拟合结果（${sections} 级）',
			'design.sections' => '级数',
			'design.band' => '拟合频段',
			'design.custom' => '自定义',
			'design.outside' => '频段外增益上限（避免放大底噪）',
			'design.predicted' => '预测降噪（dB）',
			'design.atInnerMic' => '耳机内侧麦克风处，相对 ANC 关',
			'design.prediction' => '预测，不是实测',
			'design.total' => '合计',
			'design.range' => ({required Object count}) => '浅色带：${count} 次佩戴的范围',
			'design.stability' => '稳定性 · 最差佩戴',
			'design.pass' => '通过',
			'design.phaseMargin' => ({required Object value}) => '相位裕量\n要求 ≥ ${value}°',
			'design.gainMargin' => ({required Object value}) => 'dB 增益裕量\n要求 ≥ ${value} dB',
			'design.allFittings' => ({required Object count}) => '${count} 次佩戴',
			'design.allStable' => '全部稳定 ✓',
			'design.quantized' => '系数量化到固件格式',
			'design.deviation' => ({required Object value}) => '偏差 < ${value} dB ✓',
			'design.poles' => '滤波器极点',
			'design.noFeedback' => '没有用反馈，不会自激。',
			'design.levels' => '档位',
			'design.levelsHint' => 'App 只能在这些档位之间切换',
			'design.levelBoth' => ({required Object ff, required Object fb}) => '前馈 ${ff}% · 反馈 ${fb}%',
			'design.levelFeedforward' => ({required Object ff}) => '前馈 ${ff}%',
			'design.levelTransparency' => '见“通透”页',
			'design.output' => '输出与运算量',
			'design.limit' => '输出限幅',
			'design.filters' => '滤波器',
			'design.filterCount' => ({required Object ff, required Object fb, required Object music}) => '前馈 ${ff} + 反馈 ${fb} + 音乐 ${music} 级',
			'design.load' => '运算量（估算）',
			'design.loadValue' => ({required Object value}) => '约 ${value} 万次乘加 / 秒',
			'design.loadHint' => 'CPU 占用要在芯片上实测，这里只按级数和采样率估算。',
			'design.save' => '另存为新版本',
			'design.saved' => ({required Object number}) => '已存为版本 ${number}',
			'design.next' => '下一步',
			'design.running' => '正在计算……',
			'design.edit' => '编辑',
			'design.cannotExport' => '不能导出',
			'design.notFound' => '没有找到可用的滤波器',
			'design.loopTitle' => '反馈环路增益（dB）',
			'design.loopBandHint' => '浅蓝区域：反馈频段',
			'design.loopBand' => '反馈频段',
			'design.mean' => '平均',
			'design.off' => '不用',
			'design.loopHint' => '工具在每一次佩戴都满足裕量的前提下，自动取最大的增益。',
			'design.musicTitle' => '音乐补偿滤波器 · 目标与拟合（dB）',
			'design.musicHint' => '让反馈不去抵消耳机自己播放的音乐。要先用反馈。',
			'design.transparencyTitle' => '通透 · 需要补回的声音（dB）',
			'design.transparencyBandHint' => '浅蓝区域：通透频段',
			'design.transparencyBand' => '通透频段',
			'design.transparencyTarget' => '目标（不戴耳机 − 戴着耳机）',
			'design.transparencyResult' => '预测结果',
			'design.transparencyOff' => '不做',
			'design.difference' => '与目标的偏差',
			'design.differenceHint' => '频段内的平均偏差，是预测，不是实测。',
			'design.needTitle' => '还缺测量',
			'design.needHint' => '通透要用“被动隔音”和“开放耳”两项。请接上人工耳声卡测量，或导入文件。',
			'design.goMeasure' => '去测量',
			'design.needMeasurements' => '先完成至少一次佩戴的测量',
			'level.strong' => '强',
			'level.medium' => '中',
			'level.weak' => '弱',
			'level.wind' => '弱（风噪环境）',
			'level.full' => '全开',
			'verify.measured' => '实测降噪（dB）',
			'verify.badge' => '实测',
			'verify.average' => ({required Object count}) => '实测平均（浅色带：${count} 次佩戴）',
			'verify.designed' => '设计时的预测',
			'verify.notMeasured' => '还没有实测',
			'verify.perFitting' => '逐次佩戴',
			'verify.mean' => '100 Hz–1 kHz 平均',
			'verify.boost' => '最大抬升',
			'verify.noise' => '底噪增加',
			'verify.result' => '结果',
			'verify.pass' => '通过',
			'verify.fail' => '不通过',
			'verify.boostValue' => ({required Object db, required Object frequency}) => '+${db} dB @ ${frequency}',
			'verify.criteria' => ({required Object reduction, required Object boost, required Object noise}) => '通过标准：平均降噪 ≥ ${reduction} dB，抬升 ≤ ${boost} dB，底噪增加 ≤ ${noise} dB(A)。',
			'verify.protection' => '保护测试',
			'verify.cupped' => '手掌捂紧耳机',
			'verify.pulled' => '耳机拔出一半',
			'verify.impact' => '110 dB 冲击声',
			'verify.blocked' => '堵住参考麦克风',
			'verify.pending' => '待测',
			'verify.startNext' => '开始下一项',
			'verify.export' => '导出',
			'verify.header' => '固件参数头文件',
			'verify.headerHint' => ({required Object file}) => '${file}，编译进固件；含设计版本和数据哈希',
			'verify.exportDebug' => '导出调试版',
			'verify.report' => '设计报告',
			'verify.reportHint' => '测量、裕量、预测、参数哈希，归档用',
			'verify.exportReport' => '导出',
			'verify.vendor' => '芯片厂商格式',
			'verify.vendorHint' => '芯片自带 ANC 时用；需要对应芯片的适配',
			'verify.vendorNone' => '暂不支持此芯片',
			'verify.productionHint' => '量产版参数要全部实测项和保护测试都通过：',
			'verify.production' => ({required Object count}) => '导出量产版（还差 ${count} 项）',
			'verify.noDesign' => '还没有存过设计版本',
			'verify.exported' => ({required Object path}) => '已导出到 ${path}',
			'verify.measureFitting' => ({required Object number}) => '实测佩戴 ${number}',
			'verify.productionReady' => '导出量产版',
			'verify.stoppedAfter' => ({required Object ms}) => '自动停下，用时 ${ms} ms',
			'verify.stopped' => '自动停下，无啸叫',
			'verify.quiet' => '无啸叫',
			'verify.howled' => '有啸叫，不通过',
			'verify.colon' => '：',
			'verify.atInner' => '内侧麦克风处',
			'verify.atEar' => '耳膜处',
			'verify.atEarHint' => '人工耳的耳膜处，相对 ANC 关',
			'verify.earMean' => '耳膜处平均',
			'verify.criteriaEar' => '都按内侧麦克风判断。耳膜处的数值供参考。',
			'check.title' => ({required Object number}) => '实测佩戴 ${number}',
			'check.load' => '装入参数',
			'check.loadHint' => ({required Object design, required Object level}) => '设计版本 ${design} · 档位 ${level}',
			'check.noise' => '降噪效果',
			'check.noiseHint' => '电脑放噪声，降噪关、开各录一次',
			'check.quiet' => '底噪',
			'check.quietHint' => '不放噪声，降噪关、开各录一次 · 保持安静',
			'protection.title' => ({required Object number, required Object count, required Object name}) => '保护测试 ${number} / ${count}：${name}',
			'protection.cupped' => ({required Object listen}) => '点“开始”后，在 10 秒内用手掌捂紧耳机，再松开。${listen}',
			'protection.pulled' => ({required Object listen}) => '点“开始”后，在 10 秒内把耳机拔出一半，再推回去。${listen}',
			'protection.impact' => ({required Object listen}) => '点“开始”后，在 10 秒内让耳机旁边响一声 110 dB 的冲击声。${listen}',
			'protection.blocked' => ({required Object listen}) => '点“开始”后，在 10 秒内用手指堵住耳机外侧的麦克风，再松开。${listen}',
			'protection.listen' => '电脑会录下这段声音，看降噪有没有啸叫、有没有自动停下。',
			'protection.nowCupped' => '请现在捂紧',
			'protection.nowPulled' => '请现在拔出一半',
			'protection.nowImpact' => '请现在放冲击声',
			'protection.nowBlocked' => '请现在堵住',
			'protection.noHowl' => '没有持续的啸叫',
			'protection.noHowlHint' => '没有录到啸叫',
			'protection.shortHowl' => ({required Object ms, required Object limit}) => '最长一次 ${ms} ms，不超过 ${limit} ms',
			'protection.howl' => '有持续的啸叫',
			'protection.howlHint' => ({required Object ms, required Object limit}) => '最长一次 ${ms} ms，超过 ${limit} ms',
			'protection.stopped' => '降噪自动停下',
			'protection.stoppedAfter' => ({required Object ms}) => '声音变大后 ${ms} ms 开始停',
			'protection.running' => '降噪没有停下',
			'protection.runningFine' => '没有啸叫，不需要停',
			'protection.runningBad' => '有啸叫，应该停下',
			'protection.question' => '你在现场听到啸叫或破音了吗？',
			'protection.no' => '没有',
			'protection.yes' => '有',
			'protection.again' => '重测',
			'protection.next' => '通过，下一项',
			'protection.last' => '通过，完成',
			'protection.failed' => '记为不通过',
			'error.project' => 'project.ini 有错误',
			'error.measurements' => '测量文件不全或有损坏',
			'error.design' => '没有找到可用的滤波器。每次佩戴都要满足稳定裕量，频段外的增益也不能超限。请缩小频段，或改变级数。',
			'error.export' => '文件写不进去',
			'error.path' => '这段录音算不出通路',
			'error.key' => '调试密钥有问题',
			'error.internal' => '程序出错',
			'start.newProject' => '新建工程',
			'start.openFolder' => '打开工程文件夹',
			'start.recent' => '最近的工程',
			'start.open' => '打开',
			'start.today' => ({required Object time}) => '今天 ${time}',
			'start.yesterday' => '昨天',
			'start.onePerSide' => '一只耳机一个工程：左右耳分开测量、分开设计。',
			'model.earphone' => '耳机',
			'model.name' => '型号名称',
			'model.side' => '哪只耳机',
			'model.chip' => '芯片',
			'model.optional' => '（可不填）',
			'model.rate' => '降噪通路采样率',
			'model.mics' => '麦克风位置备注',
			'model.pass' => '通过标准',
			'model.passHint' => '第 4 步按它判断每次佩戴是否通过',
			'model.reduction' => '100 Hz–1 kHz 平均降噪，至少',
			'model.boost' => '最大抬升，不超过',
			'model.noise' => '底噪增加，不超过',
			'model.safety' => '安全要求',
			'model.safetyHint' => '达不到就不能导出',
			'model.phaseMargin' => '相位裕量，至少',
			'model.gainMargin' => '增益裕量，至少',
			'model.limit' => '输出限幅',
			'model.range' => ({required Object from, required Object to}) => '${from} 到 ${to}',
			'model.key' => '调试密钥',
			'model.keyMade' => '已生成',
			'model.keyMissing' => '没有',
			'model.keyHint' => '只有编进这把密钥的调试固件，才接受本工程下发的参数。请把 design_key.h 交给固件工程师，不要公开。',
			'model.keyCreate' => '生成密钥',
			'model.showInFolder' => '在文件夹中显示',
			'model.folder' => '工程文件夹',
			'model.openFolder' => '打开文件夹',
			'model.foot' => '改了采样率，要重新测量。',
			'connect.button' => '连接样机',
			'connect.title' => '连接样机',
			'connect.hint' => '请打开耳机，放在电脑旁边。样机要刷调试固件，并编进本工程的密钥。',
			'connect.hintSimulated' => '示例工程接的是模拟耳机，不用真耳机。',
			'connect.find' => '找到耳机',
			'connect.found' => ({required Object model, required Object version}) => '${model} · 调试固件 ${version}',
			'connect.bind' => '绑定这台电脑',
			'connect.bindHint' => '请在耳机上按键确认。每个工程只需要一次。',
			'connect.check' => '检查调试功能',
			'connect.cancel' => '取消',
			'connect.retry' => '重试',
			'run.title' => ({required Object number}) => '测量佩戴 ${number}',
			'run.hint' => '把耳机重新戴到人工耳上。测完之前不要碰耳机，也不要动线。',
			'run.sweepHint' => ({required Object repeats}) => '耳机播放扫频，${repeats} 次 · 保持安静',
			'run.noiseHint' => '外部音箱放噪声',
			'run.left' => ({required Object seconds}) => '剩 ${seconds} 秒',
			'run.copying' => '传回电脑',
			'run.passiveHint' => '人工耳录音 · 没有接声卡时跳过',
			'run.begin' => '开始',
			'run.stop' => '停止',
			'run.close' => '完成',
			'run.passiveBeside' => '人工耳同时录音',
			'bandDialog.feedforward' => '前馈频段',
			'bandDialog.feedback' => '反馈频段',
			'bandDialog.transparency' => '通透频段',
			'bandDialog.from' => '从',
			'bandDialog.to' => '到',
			'bandDialog.outside' => '频段外增益上限',
			'bandDialog.hint' => '越小越稳，走路和风声不容易触发保护；但频段内的降噪会变差。',
			'bandDialog.cancel' => '取消',
			'bandDialog.ok' => '确定',
			'levelDialog.title' => '编辑档位',
			'levelDialog.level' => '档位',
			'levelDialog.first' => ({required Object name}) => '${name}（默认）',
			'levelDialog.delete' => '删除',
			'levelDialog.add' => '添加档位',
			'levelDialog.hint' => '第一档是耳机的默认档。每一档都会单独检查稳定裕量。',
			'deviceError.notFound' => '没有找到耳机。请确认耳机已开机、放在电脑旁边，并且没有连着其他 App。',
			'deviceError.noBluetooth' => '这台电脑不能用蓝牙，或者没有给本 App 蓝牙权限。',
			'deviceError.noDebugFirmware' => '这只耳机不是带降噪调试的调试固件。',
			'deviceError.noStorage' => '这只耳机没有离线存储，不能测量。',
			'deviceError.notBound' => '耳机没有接受绑定。请重试，并在耳机上按键确认。',
			'deviceError.bindingUnknown' => '耳机不认识这台电脑了，可能恢复过出厂设置。请重新绑定。',
			'deviceError.otherEarphone' => '这不是本工程绑定的那只耳机。',
			'deviceError.lost' => '和耳机的连接断了。',
			'deviceError.busy' => '耳机正在通话或录音，请稍后再试。',
			'deviceError.storageFull' => '耳机的存储快满了，放不下这次测量。',
			'deviceError.interrupted' => '测量被打断了，例如来了电话。请重测。',
			'deviceError.gaps' => '有数据丢失，这次测量不能用。请重测。',
			'deviceError.overload' => '麦克风过载了。请把声音调小再测。',
			'deviceError.limits' => '固件不允许这样的音量或参数。',
			'deviceError.wrongKey' => '密钥不对：样机的固件没有编进本工程的密钥。',
			'deviceError.noiseWeak' => '噪声太小，或者环境太吵。请调大音箱音量再测。',
			'deviceError.path' => '这段录音算不出通路，请重测。',
			'deviceError.cancelled' => '已停止。',
			'deviceError.other' => '出错了，请重试。',
			'deviceError.noBlock' => '这个设计版本没有签名的参数，可能是在生成密钥之前存的。请回到“设计”，另存为新版本。',
			'deviceError.unstable' => '耳机的保护停掉了降噪：这个设计在这里不稳定。请减小反馈增益，或缩小反馈频段。',
			'deviceError.soundLost' => '声卡断开了。请接好再重测。',
			'deviceError.earDenied' => '没有麦克风权限，录不到人工耳。请在系统设置里允许 OpenANC Designer 使用麦克风。',
			'deviceError.earSilent' => '人工耳麦克风没有声音。请检查接线、供电和声卡的输入。',
			'deviceError.earOverload' => '人工耳麦克风过载了。请调小声卡的输入增益，再重测。之前测的“开放耳”和“被动隔音”也要重测。',
			'deviceError.earWeak' => '外部噪声不够响，被环境声盖住了一部分。请调大音箱，再重测。之前测的“开放耳”和“被动隔音”也要重测。',
			'advice.badge' => '建议',
			'advice.all' => ({required Object count}) => '全部 ${count} 条',
			'advice.title' => '建议',
			'advice.close' => '关闭',
			'advice.note' => 'App 不会自己改，点了按钮才改，也可以随时改回来。试算是预测，请以实测为准。',
			'advice.sentence' => ({required Object title}) => '${title}。',
			'advice.leakTitle' => ({required Object number}) => '佩戴 ${number} 漏气，降噪最少',
			'advice.leakText' => ({required Object drop}) => '200 Hz 以下比其他几次低约 ${drop} dB，降噪也最少。先检查耳塞大小和出声孔的密封，再重测。',
			'advice.leakShort' => ({required Object number}) => '佩戴 ${number} 漏气，降噪最少。先改善耳塞的密封，再重测这一次。',
			'advice.within' => ({required Object change}) => '${change}，抬升就能达标',
			'advice.better' => ({required Object change}) => '${change}，降噪更好',
			'advice.feedforwardSections' => ({required Object count}) => '前馈改成 ${count} 级',
			'advice.feedforwardBand' => ({required Object band}) => '前馈频段改成 ${band}',
			'advice.feedback' => '用上反馈',
			'advice.feedbackSections' => ({required Object count}) => '反馈改成 ${count} 级',
			'advice.feedbackBand' => ({required Object band}) => '反馈频段改成 ${band}',
			'advice.withinText' => ({required Object frequency, required Object from, required Object to, required Object limit, required Object reduction, required Object load}) => '试算：${frequency} 的抬升从 ${from} dB 降到 ${to} dB，标准是不超过 ${limit} dB。${reduction}${load}。',
			'advice.reductionSame' => '平均降噪不变',
			'advice.reductionChanged' => ({required Object from, required Object to}) => '平均降噪从 ${from} dB 变为 ${to} dB',
			'advice.loadMore' => ({required Object percent}) => '，运算量增加约 ${percent}%',
			'advice.betterText' => ({required Object from, required Object to, required Object boost, required Object load}) => '试算：平均降噪从 ${from} dB 增加到 ${to} dB，最大抬升 ${boost} dB${load}。稳定裕量仍然达标。',
			'advice.betterOver' => ({required Object from, required Object to, required Object load, required Object boost, required Object limit}) => '试算：平均降噪从 ${from} dB 增加到 ${to} dB${load}。最大抬升 ${boost} dB，超过标准 ${limit} dB，改完还要接着调。',
			'advice.changeTo' => ({required Object value}) => '改成 ${value}',
			'advice.useFeedback' => '用上反馈',
			'advice.sections' => ({required Object count}) => '${count} 级',
			'advice.howlCupped' => '捂紧耳机时',
			'advice.howlPulled' => '耳机拔出一半时',
			'advice.howlImpact' => '响冲击声时',
			'advice.howlBlocked' => '堵住外侧麦克风时',
			'advice.howled' => ({required Object when, required Object ms}) => '${when}啸叫了 ${ms} ms',
			'advice.heard' => ({required Object when}) => '${when}听到了啸叫或破音',
			'advice.howlShort' => ({required Object title, required Object db, required Object trial}) => '${title}。请把增益裕量提高到 ${db} dB。${trial}',
			'advice.howlText' => ({required Object from, required Object to, required Object trial}) => '反馈增益太高。把增益裕量从 ${from} dB 提高到 ${to} dB，再到“设计”另存为新版本，重新实测。${trial}',
			'advice.trialLess' => ({required Object db}) => '试算：平均降噪会少 ${db} dB。',
			'advice.trialSame' => '试算：平均降噪几乎不变。',
			'advice.worseTitle' => ({required Object db}) => '实测比预测少 ${db} dB',
			'advice.worseText' => '固件的降噪通路可能和测量时不一样，例如增益或采样率改过，也可能是音箱挪了位置。请重新测量通路，再设计。',
			'advice.outlierTitle' => ({required Object number, required Object db}) => '佩戴 ${number} 比其他几次少 ${db} dB',
			'advice.outlierText' => '多半是没戴好或漏气。请重新戴好，再测一次。经常这样，就要改善耳塞的密封。',
			'advice.boostTitle' => '实测抬升超标',
			'advice.boostText' => ({required Object frequency, required Object db, required Object limit}) => '${frequency} 抬升了 ${db} dB，标准是不超过 ${limit} dB。请回到“设计”，看那里的建议。改完另存为新版本，再实测。',
			'advice.noiseTitle' => '底噪增加太多',
			'advice.noiseText' => ({required Object db, required Object limit}) => '增加了 ${db} dB(A)，标准是不超过 ${limit} dB(A)。多半是滤波器放大了麦克风自己的噪声。请回到“设计”，减少反馈级数，或调小频段外增益上限，再实测。',
			'advice.goMeasure' => '去测量',
			'advice.goDesign' => '去设计',
			'learn.title' => '第一次用？',
			'learn.guide' => '调试指南',
			'learn.guideHint' => '要准备什么、每一步怎么做、效果不好时改哪里',
			'learn.example' => '示例工程',
			'learn.exampleHint' => '合成的耳机，数据都是算出来的。不用真耳机，就能把四步练一遍。',
			'learn.failed' => ({required Object path}) => '打不开：${path}',
			'openEar.title' => '测量开放耳',
			'openEar.hint' => '把耳机从人工耳上取下来。不要动人工耳和音箱，音量也不要改。',
			'openEar.quiet' => '环境声',
			'openEar.quietHint' => ({required Object seconds}) => '不放声音，录 ${seconds} 秒 · 保持安静',
			'openEar.noise' => '开放耳',
			'openEar.noiseHint' => ({required Object seconds}) => '外部音箱放噪声，${seconds} 秒',
			'sound.title' => '设置声卡',
			'sound.meter' => '对着人工耳说话，这里会跳动',
			'sound.level' => ({required Object db}) => '${db} dBFS',
			'sound.tryOut' => '放噪声试听',
			'sound.calibrate' => '校准',
			'sound.calibrateTitle' => '校准（可以不做）',
			'sound.calibrateHint' => '把声校准器（1 kHz）套在人工耳麦克风上，再点“校准”。不校准也能设计通透，只是图上看不到声压级。',
			'sound.calibrated' => ({required Object day}) => '已校准 · ${day}',
			'sound.noTone' => '没有听到 1 kHz 的校准音。请检查声校准器有没有打开、套好。',
			'sound.keep' => '设好以后，不要再动声卡增益、音箱音量和音箱位置。动过，就要重测“开放耳”和“被动隔音”。',
			'sound.input' => ({required Object number}) => '输入 ${number}',
			'importDialog.title' => '导入测量文件',
			'importDialog.hint' => '可以导入频率响应（CSV、TXT、FRD）和双声道录音（WAV）。原文件不会改动，工程里会留一份副本。',
			'importDialog.file' => '文件',
			'importDialog.content' => '内容',
			'importDialog.use' => '用作',
			'importDialog.check' => '检查',
			'importDialog.complex' => '实部、虚部',
			'importDialog.polar' => '幅度（dB）、相位',
			'importDialog.level' => '幅度（dB）',
			'importDialog.recording' => ({required Object rate, required Object seconds}) => '录音 · ${rate} kHz · ${seconds} 秒',
			'importDialog.coherence' => ({required Object value}) => '相干性 ${value}',
			'importDialog.replaces' => '会替换现有的测量',
			'importDialog.noPhase' => '没有相位，不能用',
			'importDialog.range' => ({required Object from, required Object to, required Object covers}) => '要从 ${from} 到 ${to}，这个文件只有 ${covers}',
			'importDialog.unreadable' => '读不出频率和数值',
			'importDialog.backwards' => '相位方向反了，不能用',
			'importDialog.twice' => '和另一个文件重复',
			'importDialog.pairs' => '次级通路和主通路要有相位，并且来自同一次佩戴。录音的左、右声道：主通路是外侧、内侧麦克风；次级通路是喇叭信号、内侧麦克风。',
			'importDialog.delay' => '次级通路要从芯片播放反噪声的位置测起，包含芯片的处理延迟。只测喇叭得到的数据，设计出来不准，还可能啸叫。',
			'importDialog.add' => '添加文件',
			'importDialog.start' => ({required Object count}) => '导入 ${count} 个文件',
			'importDialog.failed' => ({required Object file}) => '没能导入：${file}',
			'importDialog.types' => '测量文件',
			_ => null,
		};
	}
}
