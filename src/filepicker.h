// Adapted from Omacut (MIT, Copyright 2026 David Heinemeier Hansson).
#pragma once

#include <QList>
#include <QObject>
#include <QUrl>

class FilePicker : public QObject {
  Q_OBJECT

public:
  explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
  virtual ~FilePicker() = default;

  virtual void open(bool images) = 0;
  virtual void folder()=0;
  virtual void save(const QUrl &) = 0;
signals:
  void openSelected(const QList<QUrl> &urls);
  void exportSelected(const QUrl &url);
  void failed(const QString &message);
};
