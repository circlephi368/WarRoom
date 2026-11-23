#include "ScreenshotDialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QRadioButton>
#include <QButtonGroup>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QGroupBox>
#include <QFileDialog>
#include <QDateTime>
#include <cmath>
#include <QPushButton>

// --------------------------------------------------------------------------
ScreenshotDialog::ScreenshotDialog(const QRectF& sceneRect, QWidget* parent)
	: QDialog(parent)
	, m_sceneRect(sceneRect)
{
	setWindowTitle(QStringLiteral("截图导出"));
	setModal(true);
	resize(460, 280);
	buildUI();
	updateInfoLabel();
}

// --------------------------------------------------------------------------
void ScreenshotDialog::buildUI()
{
	auto* mainLayout = new QVBoxLayout(this);

	// 分辨率预设组
	auto* presetGroup = new QGroupBox(QStringLiteral("分辨率设置"), this);
	auto* presetLayout = new QVBoxLayout(presetGroup);

	auto* btnGroup = new QButtonGroup(this);

	m_radio1x   = new QRadioButton(QStringLiteral("1x  屏幕原始"), presetGroup);
	m_radio2x   = new QRadioButton(QStringLiteral("2x  高清（推荐）"), presetGroup);
	m_radio3x   = new QRadioButton(QStringLiteral("3x  超清打印"), presetGroup);
	m_radioCustom = new QRadioButton(QStringLiteral("自定义宽度:"), presetGroup);

	btnGroup->addButton(m_radio1x,    1);
	btnGroup->addButton(m_radio2x,    2);
	btnGroup->addButton(m_radio3x,    3);
	btnGroup->addButton(m_radioCustom, 0);

	m_radio2x->setChecked(true);  // 默认 2x

	presetLayout->addWidget(m_radio1x);
	presetLayout->addWidget(m_radio2x);
	presetLayout->addWidget(m_radio3x);

	// 自定义宽度行
	auto* customRow = new QHBoxLayout();
	customRow->addWidget(m_radioCustom);
	m_customWidthSpin = new QSpinBox(presetGroup);
	m_customWidthSpin->setRange(200, 100000);
	m_customWidthSpin->setValue(static_cast<int>(m_sceneRect.width() * 2 + 0.5));
	m_customWidthSpin->setSuffix(QStringLiteral(" px（高度等比）"));
	m_customWidthSpin->setEnabled(false);  // 默认禁用，选中自定义时才启用
	customRow->addWidget(m_customWidthSpin, 1);
	presetLayout->addLayout(customRow);

	mainLayout->addWidget(presetGroup);

	// 预估信息（只读）
	m_infoLabel = new QLabel(this);
	m_infoLabel->setWordWrap(true);
	mainLayout->addWidget(m_infoLabel);
	mainLayout->addStretch(1);

	// 按钮行
	auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Cancel, this);

	auto* copyBtn = btnBox->addButton(QStringLiteral("复制到剪贴板"), QDialogButtonBox::ActionRole);
	auto* saveBtn = btnBox->addButton(QStringLiteral("保存为 PNG..."), QDialogButtonBox::ActionRole);

	mainLayout->addWidget(btnBox);

	// 信号连接
	connect(btnGroup, &QButtonGroup::buttonClicked, this, [this, btnGroup](QAbstractButton*) {
		onPresetChanged(btnGroup->checkedId());
	});
	connect(m_customWidthSpin, QOverload<int>::of(&QSpinBox::valueChanged),
		this, &ScreenshotDialog::onCustomWidthChanged);
	connect(saveBtn, &QPushButton::clicked, this, &ScreenshotDialog::onSaveClicked);
	connect(copyBtn, &QPushButton::clicked, this, &ScreenshotDialog::onCopyClicked);
	connect(btnBox->button(QDialogButtonBox::Cancel), &QPushButton::clicked,
		this, &QDialog::reject);
}

// --------------------------------------------------------------------------
void ScreenshotDialog::onPresetChanged(int id)
{
	if (id == 0) {
		m_config.mode = ExportConfig::CustomWidth;
		m_customWidthSpin->setEnabled(true);
		m_config.outputWidth = m_customWidthSpin->value();
		m_config.dpiScale = 0.0;  // 自定义模式不用 dpiScale
	} else {
		m_config.mode = ExportConfig::Preset;
		m_customWidthSpin->setEnabled(false);
		m_config.dpiScale = static_cast<qreal>(id);
		m_config.outputWidth = 0;
	}
	updateInfoLabel();
}

// --------------------------------------------------------------------------
void ScreenshotDialog::onCustomWidthChanged(int v)
{
	if (m_config.mode == ExportConfig::CustomWidth) {
		m_config.outputWidth = v;
		updateInfoLabel();
	}
}

// --------------------------------------------------------------------------
qreal ScreenshotDialog::currentDpiScale() const
{
	if (m_config.mode == ExportConfig::CustomWidth && m_sceneRect.width() > 0) {
		return m_config.outputWidth / m_sceneRect.width();
	}
	return m_config.dpiScale;
}

// --------------------------------------------------------------------------
int ScreenshotDialog::targetOutputWidth() const
{
	if (m_config.mode == ExportConfig::CustomWidth) return m_config.outputWidth;
	qreal ds = currentDpiScale();
	return static_cast<int>(m_sceneRect.width() * ds + 0.5);
}

// --------------------------------------------------------------------------
void ScreenshotDialog::updateInfoLabel()
{
	const qreal ds = currentDpiScale();
	const int outW = targetOutputWidth();
	const int outH = static_cast<int>(m_sceneRect.height() * ds + 0.5);

	// PNG 大小预估：按 32bpp 原始大小 × 压缩比估算
	// 压缩比 0.02~0.15（看内容复杂度），取中间值 0.06
	const qint64 rawBytes = static_cast<qint64>(outW) * outH * 4;
	const qint64 estPngBytes = static_cast<qint64>(rawBytes * 0.06);

	QString sizeStr;
	if (estPngBytes >= 1024 * 1024) {
		sizeStr = QStringLiteral("~%1 MB").arg(estPngBytes / (1024.0 * 1024.0), 0, 'f', 1);
	} else if (estPngBytes >= 1024) {
		sizeStr = QStringLiteral("~%1 KB").arg(estPngBytes / 1024.0, 0, 'f', 0);
	} else {
		sizeStr = QStringLiteral("< 1 KB");
	}

	m_infoLabel->setText(QStringLiteral(
		"<b>裁剪区域</b>: %1 × %2 场景单位<br>"
		"<b>输出分辨率</b>: %3 × %4 物理像素（%5x）<br>"
		"<b>预估 PNG 大小</b>: %6<br>"
		"<i>（模组内嵌 QWidget 控件在 PNG 中可能缺失）</i>")
		.arg(m_sceneRect.width(), 0, 'f', 0)   // %1
		.arg(m_sceneRect.height(), 0, 'f', 0)  // %2
		.arg(outW)                              // %3
		.arg(outH)                              // %4
		.arg(ds, 0, 'f', 1)                     // %5 dpiScale (如 2.0)
		.arg(sizeStr));                         // %6
}

// --------------------------------------------------------------------------
void ScreenshotDialog::onSaveClicked()
{
	QString defaultName = QStringLiteral("warroom_%1.png")
		.arg(QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss"));

	QString selectedFilter;
	QString savePath = QFileDialog::getSaveFileName(this,
		QStringLiteral("保存图片"),
		defaultName,
		QStringLiteral("PNG 图片 (*.png);;JPEG 图片 (*.jpg)"),
		&selectedFilter);

	if (savePath.isEmpty()) return;

	// 根据过滤器判断要追加的后缀
	QString suffix;
	if (selectedFilter.contains("jpg", Qt::CaseInsensitive)) {
		suffix = ".jpg";
	} else {
		suffix = ".png";
	}
	if (!savePath.endsWith(suffix, Qt::CaseInsensitive)) {
		savePath += suffix;
	}

	m_savePath = savePath;
	accept();
	emit saveRequested();
}

// --------------------------------------------------------------------------
void ScreenshotDialog::onCopyClicked()
{
	m_savePath.clear();
	accept();
	emit copyRequested();
}
