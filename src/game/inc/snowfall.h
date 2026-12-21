//---------------------------------------------------------------------------

#ifndef _SNOWFALL_H_
#define _SNOWFALL_H_

#include <sim.h>
#include <simNetObject.h>
#include <inspect.h>
#include "simRenderGrp.h"
//---------------------------------------------------------------------------

class Snowfall : public SimNetObject
{
  public:
	static bool precipitation;

private:
	typedef SimNetObject Parent;
	enum {
		updateIntensity = 1 << 0,
		updateWind      = 1 << 1,
		updateRendering = 1 << 2,
	};

protected:
   class Image : public SimRenderImage
   {
	protected:
		SimManager*	manager;
		GFXBitmap*	bitmap;
		SimRenderImage::ImageType imageType;
		Point3F     point[6];

		void			init();
		void			renderRain(TSRenderContext &rc);
		void			renderSnow(TSRenderContext &rc);

		friend class Snowfall;

  	public:
		void render(TSRenderContext &rc);
   };
  	Image       	image;
	float				intensity;
	Point3F        wind;
	float				intensityLimit;
	bool				suspendRendering;

	void				init();
   bool				onAdd();

public:
	Snowfall();
	bool processQuery(SimQuery*);
	bool processArguments(int argc, const char **argv);

	void setIntensity(float value);
	void setWind(const Point2F &direction);
	void setRendering(bool v);
	void setImageType(SimRenderImage::ImageType type);
	void resetColor();

   void inspectRead(Inspect *inspector);
   void inspectWrite(Inspect *inspector);

	// Persistent IO
	DECLARE_PERSISTENT(Snowfall);
	Error read( StreamIO &, int version, int );
	Error write( StreamIO &, int version, int );
	DWORD packUpdate(Net::GhostManager *gm, DWORD mask, BitStream *stream);
	void unpackUpdate(Net::GhostManager *gm, BitStream *stream);
};

#endif
