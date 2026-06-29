#ifndef PM1603_GLOBAL_H
#define PM1603_GLOBAL_H

#include <QtCore/qglobal.h>

#if defined(PM1603_LIBRARY)
#  define PM1603SHARED_EXPORT Q_DECL_EXPORT
#else
#  define PM1603SHARED_EXPORT Q_DECL_IMPORT
#endif

#define PLUGIN_EXPORT PM1603SHARED_EXPORT

#endif // PM1603_GLOBAL_H
