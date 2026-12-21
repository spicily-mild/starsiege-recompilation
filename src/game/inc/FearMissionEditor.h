#ifndef _FEARMISSIONEDITOR_H_
#define _FEARMISSIONEDITOR_H_

#include "sim.h"
#include "sim3Dev.h"
#include "simaction.h"
#include "simRenderGrp.h"
#include "simGuiCanvas.h"
#include "simSetIterator.h"
#include "simGuiTSCtrl.h"
#include "g_surfac.h"
#include "g_bitmap.h"
#include "ts_camera.h"
#include "m_mul.h"
#include "simContainer.h"
#include "simGame.h"
#include "netPacketStream.h"
#include "netGhostManager.h"


class FearMissionEditor : public SimObject
{
   friend class FearMissionPlugin;

   private:

      typedef SimObject Parent;

      //
      class SelectionSet : public SimSet
      {
         public:

            void           deleteSet();
            void           clearSet();
            SimObject *    addObject( SimObject * obj );
            void           removeObject( SimObject * obj );
            void           calcCentroid();
            bool           anyItemLocked();
            bool           objectInSet( const SimObject * obj );
            Point3F &      getCentroid(){ return( mCentroid ); }

         private:

            typedef SimSet Parent;
            Point3F        mCentroid;

      } mSelection;


   private:
      struct InfoEntry
      {
         int            mId;
         int            mNum;
         TMat3F         mTmat;
         SimManager *   mManager;
      };
      Vector<InfoEntry> mUndoInfo;

   public:

      int getWorldId( SimObject * obj );

   private:

      Point3F           mPlaneXYIntercept;
      Point3F           mPlaneXYOffset;
      float             mPlaneZIntercept;
      float             mPlaneZOffset;
      DWORD             mLastTime;
      float             mRotationSnap;
      EulerF            mRotSum;
      Point3F           mGranularity;
      Point2I           mLastMousePos;

      //
      class RenderImage : public SimRenderImage
      {
         public:

            RenderImage(){ itype = SimRenderImage::Overlay; }
            void render( TSRenderContext &rc);

            SimManager *         mManager;
            FearMissionEditor *  mME;
      } mRenderImage;

   public:

      //
      class TypeInfo
      {
         public:

            TypeInfo();
            ~TypeInfo();

            char *                  mClassName;
            DWORD                   mPlaceMask;
            Resource<GFXBitmap>     mSelectedBmp;
            Resource<GFXBitmap>     mUnselectedBmp;
      };

      Vector<TypeInfo *>   mTypeInfo;

      DWORD                mGrabMask;
      DWORD                mDefPlaceMask;
      Resource<GFXBitmap>  mDefSelectedBmp;
      Resource<GFXBitmap>  mDefUnselectedBmp;
      Resource<GFXBitmap>  mLockSelectedBmp;
      Resource<GFXBitmap>  mLockUnselectedBmp;

      DWORD getPlaceMask( const SimObject * obj );
      TypeInfo * getTypeInfo( const SimObject * obj );
      TypeInfo * getTypeInfo( const char * name );
      bool removeTypeInfo( const char * name );
      bool addTypeInfo( const char * name, int mask, const char * selBmpName, const char * unselBmpName );

      // inline
      void setGrabMask( DWORD mask ){ mGrabMask = mask; }
      void setDefPlaceMask( DWORD mask ){ mDefPlaceMask = mask; }

   private:

      SimCollisionInfo  mGrabInfo;
      SimCollisionInfo  mPlaceInfo;
      Point3F           copyPosition;

      // helper functions
      SimObject *    getCamera();

      // simObject methods
	   bool     onAdd();
	   void     onRemove();
      void     onDeleteNotify(SimObject * obj);
      bool     processEvent( const SimEvent * event );
      bool     processQuery( SimQuery * query );

      // events
      bool     onSim3DMouseEvent( const Sim3DMouseEvent * event );
      bool     onSimEditEvent( const SimEditEvent * event );
      bool     onSimGainFocusEvent( const SimGainFocusEvent * event );
      bool     onSimLoseFocusEvent( const SimLoseFocusEvent * event );
      bool     onSimInputPriorityQuery( SimInputPriorityQuery * query );
      bool     onSimRenderQueryImage( SimRenderQueryImage * query );

      bool getPlaneIntercepts( const Sim3DMouseEvent * event );
      bool getLOSIntercept( const Sim3DMouseEvent * event, SimCollisionInfo * info, DWORD allowedTypes, int objId = -1 );
      void getSystemKeys();
      void getConsoleOptions();

      SimGroup * getAddGroup();

      // edit stuff
      bool getTransform( SimObject * obj, TMat3F & transform );
      bool setTransform( SimObject * obj, TMat3F & transform );
      void moveObjectRelative( SimObject * obj, Point3F & delta, bool allowRecurse = true );
      void moveObjectAbsolute( SimObject * obj, Point3F & pos, bool allowRecurse );
      void dropObjectDown( SimObject * obj, bool allowRecurse = true );
      bool getDropTarget( int dropType, Point3F & target );
      void onDrop( SimObject * obj, int dropType, bool allowRecurse = true );
      void rotateObject( SimObject * obj, Point3F & anchor, EulerF & rot, bool allowRecurse = true );

      enum {
         DropAtCamera,
         DropWithRotAtCamera,
         DropBelowCamera,
         DropToScreenCenter,
         DropToSelectedObject,
         DropToCopyPosition,
      };

      enum {
         RotateXAxis,
         RotateYAxis,
         RotateZAxis,
      };

      enum {
         InputFocus              =     BIT(0),
         RenderHandles           =     BIT(2),
         LeftMouseDrag           =     BIT(3),
         SnapToGrid              =     BIT(5),
         ConstrainXAxis          =     BIT(6),
         ConstrainYAxis          =     BIT(7),
         ConstrainZAxis          =     BIT(8),
         SnapRotations           =     BIT(9),
         DropToGround            =     BIT(10),
         ShowEditObjects         =     BIT(11),
         UsePlaneMovement        =     BIT(12),
         Mod1                    =     BIT(13),
         Mod2                    =     BIT(14),
         Mod3                    =     BIT(15),
      };

      BitSet32          mFlags;
      int               mDropType;

   private:

      int               mRotateAxis;
      SimManager *      mTargetManager;
      SimGui::Canvas *  mCanvas;
      TMat3F            mBookmarkPos[10];

   public:

      enum {
         HandCursor = 0,
         LockCursor,
         RotateCursor,
         MoveCursor,
         ArrowCursor,
         GrabHand,
      };

      struct CursorInfo
      {
         Resource<GFXBitmap>  mBmp;
         Point2I              mHotspot;
         int                  mCursorId;
      };

      Vector<CursorInfo *>    mCursors;

      FearMissionEditor();
      ~FearMissionEditor();

      bool init();
      void lockManager();
      void unlockManager();

      SimObject * addObject( SimObject * obj );
      SimObject * getObject( UINT objID );

      void copySelection();
      void dropSelection();
      void pasteFile( const char * name, bool toCopyPosition = false );
      void pasteSelection();
      void deleteSelection();
      void placeBookmark( int index );
      void gotoBookmark( int index );
      void saveInfo( SimObject * obj, bool allowRecurse = true );
      void restoreInfo();
      void loadCursor( const int cursorId, const char * name, Point2I & hotspot );
      void setCursor( const int cursorId );
      void loadBitmap( Resource<GFXBitmap> & hBitmap, const char * name );
      void rebuildCommandMap();

      // inline functions
      SimManager * getManager(){ return( mTargetManager ); }
      void setManager( SimManager * manager ){ mTargetManager = manager; }
      SimGui::Canvas * getCanvas(){ return( mCanvas ); }
      void setCanvas( SimGui::Canvas * canvas ){ mCanvas = canvas; }
};

#endif
