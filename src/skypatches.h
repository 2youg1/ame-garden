#pragma once
#include "acerframe.h"
namespace momiji {
// A soft opening close to the zenith, skylight returned by the pond,
// and a second narrower opening above the eastern bank. In garden axes.
inline const V highSky=(Y*.84f+K*.377f+R*.197f).unit();
inline const V reflectedSky=(-Y*.712f+K*.542f-R*.409f).unit();
inline const V bankSky=(R*.713f+Y*.468f-K*.54f).unit();
inline const V apertures[]={highSky,reflectedSky,bankSky};
}
