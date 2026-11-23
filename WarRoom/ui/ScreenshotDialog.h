#pragma once

#include <QDialog>
#include <QRectF>

class QLabel;
class QDoubleSpinBox;
class QSpinBox;
class QRadioButton;
class QButtonGroup;

// --------------------------------------------------------------------------
// ScreenshotDialog —— 框选确认后的导出参数窗口
//
// 接收一个 sceneRect（场景坐标），根据用户选择的分辨率生成 PNG：
//   - 预设按钮组：1x / 2x / 3x
//   - 自定义宽度（像素），高度等比
//
// 导出执行后 emit 两个信号之一，MainWindow 据此调 renderToImage + 保存/复制。
// --------------------------------------------------------------------------
class ScreenshotDialog : public QDialog
{
	Q_OBJECT

public:
	// outputWidth 为 0 表示让 renderToImage 用 dpiScale 算（预设模式），
	// 非 0 表示用户指定了固定宽度（自定义模式）
	struct ExportConfig {
		enum Mode { Preset, CustomWidth };
		Mode mode = Preset;
		qreal dpiScale = 2.0;      // 预设模式用
		int outputWidth = 0;        // 自定义模式用，高度等比
	};

	ScreenshotDialog(const QRectF& sceneRect, QWidget* parent = nullptr);

	// 拿到最终选定的配置
	ExportConfig config() const { return m_config; }
	// 拿到保存目标路径（空 = 用户点了复制）
	QString savePath() const { return m_savePath; }

public slots:
	void onSaveClicked();
	void onCopyClicked();

signals:
	void saveRequested();     // 点"保存为 PNG..."
	void copyRequested();     // 点"复制到剪贴板"
	void cancelled();         // 点取消或关闭

private slots:
	void onPresetChanged(int id);
	void onCustomWidthChanged(int v);

private:
	void buildUI();
	void updateInfoLabel();       // 根据当前参数更新预估信息
	qreal currentDpiScale() const;
	int targetOutputWidth() const;

	QRectF m_sceneRect;            // 传入的裁剪区域（场景坐标）
	ExportConfig m_config;
	QString m_savePath;

	// UI 成员
	QRadioButton* m_radio1x = nullptr;
	QRadioButton* m_radio2x = nullptr;
	QRadioButton* m_radio3x = nullptr;
	QRadioButton* m_radioCustom = nullptr;
	QSpinBox*     m_customWidthSpin = nullptr;
	QLabel*       m_infoLabel = nullptr;
};
