// Earlier getTOS inline (flag address in its own local), as in the original TU; see ts_camera.h
#define SS_TS_CAMERA_GETTOS_REV1
#include <grdFile.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

#include <ssShellControls.h>
#include <ssShapeInstance.h>
#include <console.h>



namespace SimGui
{

#define GUI_SHAPE_VIEW_PAD_SHAPE_RESOURCE "herc_pad.dts"
#define GUI_SHAPE_VIEW_AMBIENT_LIGHT_INTENSITY 0.7f
#define GUI_SHAPE_VIEW_DIRECTIONAL_LIGHT_INTENSITY 1.0f
#define GUI_SHAPE_VIEW_SCREEN_RIGHT 0x27f
#define GUI_SHAPE_VIEW_SCREEN_BOTTOM 0x1df
#define GUI_SHAPE_VIEW_KEYBOARD_ANGLE_STEP 0.1f
#define GUI_SHAPE_VIEW_BACKDROP_Z 3.7659818e-6f

#define GuiShapeViewFullTurn float( M_2PI )

void __fastcall loadOverlayBitmapArrayFromTag( GuiShapeView *view, Int32 bitmapArrayTag );
static void __fastcall setCameraAnglesFromInput( GuiShapeView *view, float heading, float tilt );

// The static PointArray: its constructor thunk calls
// TS::PointArray::PointArray(), and the destructor thunk calls its destructor.
static TS::PointArray gGuiShapeViewPointArray;

//@WRITTEN 0x004ecd74 GuiShapeView::GuiShapeView
GuiShapeView::GuiShapeView()
{
   camera = 0;
   sceneLighting = 0;
   directionalLight = 0;
   displayedShapeInstance = 0;
   fovHalfAngle = 0.3f;
   nearPlane = 1.0f;
   farPlane = 1.0e7f;
   cameraDistance = 0;
   cameraTilt = 0;
   cameraHeading = float( M_PI );
   displayedShapeName[ 0 ] = 0;
   active = true;
   keyboardControlsEnabled = false;
   cameraTiltMin = 0.0f;
   cameraTiltMax = 0.5f;
   cameraDistanceScale = 1.0f;
   padShapeInstance = 0;
   rotationActive = true;
   rotationStartArmed = 0;
   rotationStartDelay = 5.0f;
   rotationTimeScale = 0.7f;
   onSelectedCursorTag = IDCUR_CRYSTAL_BALL;
   ownsDisplayedShapeInstance = 0;
   autoRotateEnabled = true;
   overlayEnabled = 0;
   overlayWorldPoint.set( 0.0f, 0.0f, 0.0f );
   overlayCyclePollLimit = 1;
   overlayCycleInterval = 0.1f;
   overlayCycleTime = 0;
   overlayBitmapIndex = 0;
   overlayCyclePollCount = 0;
   interactionEnabled = true;
   renderPadShape = true;
}

//@WRITTEN 0x004eced8 GuiShapeView::onAdd
bool GuiShapeView::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   loadOverlayBitmapArrayFromTag( this, IDPBA_HARDPOINT_ANIM );

   camera = new TS::PerspectiveCamera( RectI( Point2I( 0, 0 ), Point2I( GUI_SHAPE_VIEW_SCREEN_RIGHT, GUI_SHAPE_VIEW_SCREEN_BOTTOM ) ),
                                       RectF( Point2F( -320.0f, 240.0f ), Point2F( 320.0f, -240.0f ) ),
                                       256.0f, 1.0e8f );

   sceneLighting = new TS::SceneLighting;
   sceneLighting->setAmbientIntensity( ColorF( GUI_SHAPE_VIEW_AMBIENT_LIGHT_INTENSITY,
                                               GUI_SHAPE_VIEW_AMBIENT_LIGHT_INTENSITY,
                                               GUI_SHAPE_VIEW_AMBIENT_LIGHT_INTENSITY ) );

   directionalLight = new TS::Light;
   directionalLight->setType( TS::Light::LightDirectional );
   directionalLight->setIntensity( GUI_SHAPE_VIEW_DIRECTIONAL_LIGHT_INTENSITY,
                                   GUI_SHAPE_VIEW_DIRECTIONAL_LIGHT_INTENSITY,
                                   GUI_SHAPE_VIEW_DIRECTIONAL_LIGHT_INTENSITY );
   sceneLighting->installLight( directionalLight );

   ResourceManager *rm = SimResource::get( manager );
   padShapeResource = rm->load( GUI_SHAPE_VIEW_PAD_SHAPE_RESOURCE, true );
   if( bool( padShapeResource ) )
   {
      padShapeInstance = new ESShapeInstance( padShapeResource, *rm );
      padShapeInstance->commitDetailLevelAndUpdate();
      padShapeInstance->setPerspectiveScale( 1.0f );
      padShapeInstance->setDetailLevel( 0 );
   }

   previewClockTime = manager->getCurrentTime();
   if( displayedShapeName[ 0 ] )
      setDisplayedShapeByName( displayedShapeName );
   return true;
}

//@WRITTEN 0x004ed5f0 GuiShapeView::onRemove
void GuiShapeView::onRemove()
{
   delete camera;
   camera = 0;

   if( ownsDisplayedShapeInstance && displayedShapeInstance )
      delete displayedShapeInstance;
   displayedShapeInstance = 0;

   if( padShapeInstance )
      delete padShapeInstance;
   padShapeInstance = 0;

   delete sceneLighting;
   sceneLighting = 0;
   ::operator delete( directionalLight );
   directionalLight = 0;
   Parent::onRemove();
}


//@WRITTEN 0x004ed6b4 loadOverlayBitmapArrayFromTag
void __fastcall loadOverlayBitmapArrayFromTag( GuiShapeView *view, Int32 bitmapArrayTag )
{
   if( !view->getManager() )
      return;

   ResourceManager *rm = SimResource::get( view->getManager() );
   if( !rm )
      return;

   const char *fileName = SimTagDictionary::getString( view->getManager(), bitmapArrayTag );
   view->overlayBitmapArray = rm->load( fileName, true );

   for( Int32 i = 0; i < GUI_SHAPE_VIEW_OVERLAY_BITMAP_COUNT; ++i )
      view->overlayBitmapArray->getBitmap( i )->attribute |= BMA_TRANSPARENT;
}

//@WRITTEN 0x004ed774 setDisplayedShapeByName
void GuiShapeView::setDisplayedShapeByName( const char *shapeName )
{
   if( ownsDisplayedShapeInstance && displayedShapeInstance )
      delete displayedShapeInstance;
   displayedShapeInstance = 0;
   ownsDisplayedShapeInstance = 0;
   displayedShapeName[ 0 ] = 0;

   if( !shapeName || !shapeName[ 0 ] )
      return;

   ResourceManager *rm;
   strcpy( displayedShapeName, shapeName );
   rm = SimResource::get( manager );
   if( !rm )
      return;

   displayedShapeResource = rm->load( shapeName, true );
   if( bool( displayedShapeResource ) )
   {
      displayedShapeInstance = new ESShapeInstance( displayedShapeResource, *rm );
      ownsDisplayedShapeInstance = 1;
      displayedShapeInstance->commitDetailLevelAndUpdate();
      cameraTilt = 0.15f;
      cameraHeading = 2.36159277f;
      displayedShapeCenter = displayedShapeInstance->getShape().fCenter;
      rotationActive = true;
      previewClockTime = manager->getCurrentTime();
   }
}


//@WRITTEN 0x004ed8f4 GuiShapeView::setVisible
void GuiShapeView::setVisible( bool visible )
{
   Parent::setVisible( visible );
   if( isVisible() )
      onPreRender();
}

//@WRITTEN 0x004ed924 GuiShapeView::onPreRender
void GuiShapeView::onPreRender()
{
   if( !flags.test( Visible ) )
      return;

   if( overlayEnabled )
   {
      float elapsed = manager->getCurrentTime();
      elapsed -= overlayCycleTime;
      ++overlayCyclePollCount;
      if( overlayCyclePollCount >= overlayCyclePollLimit && elapsed >= overlayCycleInterval )
      {
         overlayBitmapIndex = ( overlayBitmapIndex + 1 ) % GUI_SHAPE_VIEW_OVERLAY_BITMAP_COUNT;
         overlayCyclePollCount = 0;
         overlayCycleTime = manager->getCurrentTime();
         setUpdate();
      }
   }

   const char *shapeName = Console->getVariable( "GuiShapeView::shape" );
   if( shapeName[ 0 ] )
   {
      if( stricmp( displayedShapeName, shapeName ) != 0 )
         setDisplayedShapeByName( shapeName );
      setUpdate();
   }

   if( displayedShapeInstance )
   {
      const float halfWidth = nearPlane * tan( fovHalfAngle );
      const float halfHeight = ( float( extent.y ) / float( extent.x ) ) * halfWidth;
      RectF worldViewport;
      worldViewport.upperL.set( -halfWidth, halfHeight );
      worldViewport.lowerR.set( halfWidth, -halfHeight );
      camera->setWorldViewport( worldViewport );
      camera->setNearDist( nearPlane );
      camera->setFarDist( farPlane );
      camera->setScreenViewport( RectI( 0, 0, extent.x, extent.y ) );

      camera->lock();
      Int32 minExtent = extent.x < extent.y ? extent.x : extent.y;
      cameraDistance = displayedShapeInstance->getShape().fRadius * 2.0f
                     + camera->projectionDistance( float( minExtent ),
                                                   displayedShapeInstance->getShape().fRadius );
      camera->unlock();

      float elapsed = manager->getCurrentTime();
      elapsed -= previewClockTime;
      if( root->getFirstResponder() == static_cast<Responder *>( this )
          && interactionEnabled )
         setUpdate();

      if( autoRotateEnabled )
      {
         if( rotationActive )
         {
            cameraHeading -= elapsed / rotationTimeScale;
            previewClockTime = manager->getCurrentTime();
            setUpdate();
         }
         else if( rotationStartArmed && elapsed > rotationStartDelay )
         {
            rotationActive = true;
            previewClockTime = manager->getCurrentTime();
            rotationStartArmed = 0;
            setUpdate();
         }
      }
   }
}

// The overlay follows `point` (off for none); a point that has moved restarts the overlay's
// animation from its first bitmap.
//@WRITTEN 0x004edd98 GuiShapeView::setOverlayWorldPoint
void GuiShapeView::setOverlayWorldPoint( const Point3F *point )
{
   overlayEnabled = point != 0;
   if( point )
   {
      if( overlayWorldPoint != *point )
      {
         overlayWorldPoint = *point;
         overlayBitmapIndex = 0;
         overlayCycleTime = manager->getCurrentTime();
         overlayCyclePollCount = 0;
      }
   }
   setUpdate();
}

//@WRITTEN 0x004edeb0 GuiShapeView::onRender
void GuiShapeView::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( root->getTopDialog() )
      root->getContentControl()->setUpdate();

   if( displayedShapeInstance )
   {
      TMat3F cameraTransform;
      cameraTransform.identity();
      cameraTransform.p = displayedShapeCenter;
      cameraTransform.p.y += -cameraDistance * cameraDistanceScale;
      cameraTransform.postRotateX( -cameraTilt );
      cameraTransform.postRotateZ( -cameraHeading );
      cameraTransform.flags |= TMat3F::Matrix_HasTranslation;
      const Point3F lightPosition = cameraTransform.p;
      cameraTransform.inverse();
      camera->setTWC( cameraTransform );
      camera->setScreenViewport(
         RectI( offset.x, offset.y, offset.x + extent.x, offset.y + extent.y ) );

      directionalLight->setPosition( lightPosition );
      Point3F lightAim = displayedShapeCenter;
      lightAim -= lightPosition;
      lightAim.normalize();
      directionalLight->setAim( lightAim );

      renderContext.setCamera( camera );
      gGuiShapeViewPointArray.reset();
      renderContext.setPointArray( &gGuiShapeViewPointArray );
      renderContext.setSurface( sfc );
      renderContext.setLights( sceneLighting );
      renderContext.lock( false );
      sfc->draw3DBegin();

      Point3F quad[ 4 ];
      quad[ 0 ].set( float( offset.x ), float( offset.y ), GUI_SHAPE_VIEW_BACKDROP_Z );
      quad[ 1 ].set( float( offset.x + extent.x ), float( offset.y ), GUI_SHAPE_VIEW_BACKDROP_Z );
      quad[ 2 ].set( float( offset.x + extent.x ), float( offset.y + extent.y ), GUI_SHAPE_VIEW_BACKDROP_Z );
      quad[ 3 ].set( float( offset.x ), float( offset.y + extent.y ), GUI_SHAPE_VIEW_BACKDROP_Z );
      sfc->setHazeSource( GFX_HAZE_NONE );
      sfc->setShadeSource( GFX_SHADE_NONE );
      sfc->setAlphaSource( GFX_ALPHA_NONE );
      sfc->setFillMode( GFX_FILL_CONSTANT );
      sfc->setFillColor( 0, 0xffffffff );
      sfc->setZTest( GFX_ZWRITE );
      sfc->addVertex( &quad[ 0 ], (DWORD)0 );
      sfc->addVertex( &quad[ 1 ], (DWORD)0 );
      sfc->addVertex( &quad[ 2 ], (DWORD)0 );
      sfc->addVertex( &quad[ 3 ], (DWORD)0 );
      sfc->emitPoly();
      sfc->setZTest( GFX_ZTEST_AND_WRITE );

      if( padShapeInstance && renderPadShape )
         padShapeInstance->render( renderContext );
      if( displayedShapeInstance )
         displayedShapeInstance->render( renderContext );

      if( Console->getBoolVariable( "GuiShapeView::DrawBBox", false ) )
      {
         Box3F box;
         TS::ObjectInstance *object = displayedShapeInstance->getNode( 0 )->fObjectList[ 0 ];
         object->getBox( displayedShapeInstance, box );
         drawWireframeBox( box, 0xea );

         float radius = displayedShapeInstance->getShape().fRadius;
         box.fMin = displayedShapeCenter;
         box.fMin -= radius;
         box.fMax = displayedShapeCenter;
         box.fMax += radius;
         drawWireframeBox( box, 0xec );
      }

      sfc->draw3DEnd();
      renderContext.unlock();

      if( overlayEnabled )
      {
         camera->lock();
         TMat3F identity( true );
         camera->pushTransform( identity );
         TS::TransformedVertex projected;
         camera->transformProject( overlayWorldPoint, &projected );
         if( projected.fStatus & TS::TransformedVertex::Projected )
         {
            GFXBitmap *bitmap = overlayBitmapArray->getBitmap( overlayBitmapIndex );
            if( bitmap )
            {
               Point2I at( Int32( projected.fPoint.x - float( bitmap->getWidth() >> 1 ) ),
                           Int32( projected.fPoint.y - float( bitmap->getHeight() >> 1 ) ) );
               sfc->drawBitmap2d( bitmap, &at, GFX_FLIP_NONE );
            }
         }
         camera->popTransform();
         camera->unlock();
      }
   }

   RectI childClip( offset, offset );
   childClip.lowerR += extent;
   childClip.upperL -= 1;
   childClip.lowerR += 1;
   sfc->setClipRect( &childClip );
   Box2I childUpdate( &childClip.upperL, &childClip.lowerR );
   sfc->setHazeSource( GFX_HAZE_NONE );
   sfc->setShadeSource( GFX_SHADE_NONE );
   sfc->setAlphaSource( GFX_ALPHA_NONE );
   sfc->setFillMode( GFX_FILL_CONSTANT );
   renderChildControls( sfc, offset, childUpdate );
}


//@WRITTEN 0x004ef1d8 drawWireframeBox
void GuiShapeView::drawWireframeBox( const Box3F &box, Int32 color )
{
   Point3F corners[ 8 ];
   corners[ 0 ].set( box.fMin.x, box.fMin.y, box.fMin.z );
   corners[ 1 ].set( box.fMin.x, box.fMax.y, box.fMin.z );
   corners[ 2 ].set( box.fMin.x, box.fMax.y, box.fMax.z );
   corners[ 3 ].set( box.fMin.x, box.fMin.y, box.fMax.z );
   corners[ 4 ].set( box.fMax.x, box.fMin.y, box.fMin.z );
   corners[ 5 ].set( box.fMax.x, box.fMax.y, box.fMin.z );
   corners[ 6 ].set( box.fMax.x, box.fMax.y, box.fMax.z );
   corners[ 7 ].set( box.fMax.x, box.fMin.y, box.fMax.z );

   Int32 first = gGuiShapeViewPointArray.addPoints( 8, corners );
   gGuiShapeViewPointArray.drawLine( first,     first + 1, color );
   gGuiShapeViewPointArray.drawLine( first + 1, first + 2, color );
   gGuiShapeViewPointArray.drawLine( first + 2, first + 3, color );
   gGuiShapeViewPointArray.drawLine( first + 3, first,     color );
   gGuiShapeViewPointArray.drawLine( first + 4, first + 5, color );
   gGuiShapeViewPointArray.drawLine( first + 5, first + 6, color );
   gGuiShapeViewPointArray.drawLine( first + 6, first + 7, color );
   gGuiShapeViewPointArray.drawLine( first + 7, first + 4, color );
   gGuiShapeViewPointArray.drawLine( first,     first + 4, color );
   gGuiShapeViewPointArray.drawLine( first + 1, first + 5, color );
   gGuiShapeViewPointArray.drawLine( first + 2, first + 6, color );
   gGuiShapeViewPointArray.drawLine( first + 3, first + 7, color );
}

//@WRITTEN 0x004ef488 GuiShapeView::onMouseDown
void GuiShapeView::onMouseDown( const Event &event )
{
   if( interactionEnabled )
   {
      dragStartMousePosition = event.ptMouse;
      dragStartCameraTilt = cameraTilt;
      dragStartCameraHeading = cameraHeading;
      rotationActive = false;
      rotationStartArmed = 0;
   }
   Parent::onMouseDown( event );
}

//@WRITTEN 0x004ef4d0 GuiShapeView::onMouseUp
void GuiShapeView::onMouseUp( const Event &event )
{
   if( interactionEnabled )
   {
      rotationStartArmed = 1;
      previewClockTime = manager->getCurrentTime();
   }
   Parent::onMouseUp( event );
}

//@WRITTEN 0x004ef4f8 GuiShapeView::onMouseDragged
void GuiShapeView::onMouseDragged( const Event &event )
{
   if( interactionEnabled )
   {
      Point2F dragDelta( float( event.ptMouse.x - dragStartMousePosition.x ),
                         float( event.ptMouse.y - dragStartMousePosition.y ) );
      dragDelta.x /= float( extent.x );
      dragDelta.y /= float( extent.y );
      dragDelta.x *= GuiShapeViewFullTurn;
      dragDelta.y *= GuiShapeViewFullTurn;
      setCameraAnglesFromInput( this, dragStartCameraHeading + dragDelta.x, dragStartCameraTilt + dragDelta.y );
   }
   Parent::onMouseDragged( event );
}

// A repeated key reaches onKeyDown while this control holds the keyboard.
//@WRITTEN 0x004ef5b8 GuiShapeView::onKeyRepeat
void GuiShapeView::onKeyRepeat( const Event &event )
{
   if( root->getFirstResponder() == static_cast<Responder *>( this ) )
      onKeyDown( event );
}

//@WRITTEN 0x004ef5d8 GuiShapeView::onKeyDown
void GuiShapeView::onKeyDown( const Event &event )
{
   if( keyboardControlsEnabled )
   {
      switch( event.diKeyCode )
      {
         case DIK_RIGHT:
            setCameraAnglesFromInput( this, cameraHeading + GUI_SHAPE_VIEW_KEYBOARD_ANGLE_STEP, cameraTilt );
            return;
         case DIK_LEFT:
            setCameraAnglesFromInput( this, cameraHeading - GUI_SHAPE_VIEW_KEYBOARD_ANGLE_STEP, cameraTilt );
            return;
         case DIK_DOWN:
            setCameraAnglesFromInput( this, cameraHeading, cameraTilt + GUI_SHAPE_VIEW_KEYBOARD_ANGLE_STEP );
            return;
         case DIK_UP:
            setCameraAnglesFromInput( this, cameraHeading, cameraTilt + -GUI_SHAPE_VIEW_KEYBOARD_ANGLE_STEP );
            return;
      }
   }
   Parent::onKeyDown( event );
}

// Helper body is recovered; the original helper's original member/free identity is not.
//@WRITTEN 0x004ef684 setCameraAnglesFromInput
static void __fastcall setCameraAnglesFromInput( GuiShapeView *view, float heading, float tilt )
{
   for( ; heading > M_2PI; heading -= GuiShapeViewFullTurn )
   {
   }
   for( ; !( heading >= 0.0f ); heading += GuiShapeViewFullTurn )
   {
   }
   if( tilt > view->cameraTiltMax )
      tilt = view->cameraTiltMax;
   if( !( tilt >= view->cameraTiltMin ) )
      tilt = view->cameraTiltMin;
   view->cameraHeading = heading;
   view->cameraTilt = tilt;
   view->setUpdate();
}

// The shape's name, the distance scale, the auto-rotate flag, then the two camera angles; the shape named is loaded.
//@WRITTEN 0x004ef71c GuiShapeView::inspectRead
void GuiShapeView::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_FONTNAME_TAG, displayedShapeName );
   insp->read( IDITG_FONTNAME_TAG, cameraDistanceScale );
   insp->read( IDITG_FONTNAME_TAG, autoRotateEnabled );
   insp->read( IDITG_FONTNAME_TAG, cameraHeading );
   insp->read( IDITG_FONTNAME_TAG, cameraTilt );
   setDisplayedShapeByName( displayedShapeName );
}

//@WRITTEN 0x004ef7c0 GuiShapeView::inspectWrite
void GuiShapeView::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_FONTNAME_TAG, displayedShapeName );
   insp->write( IDITG_FONTNAME_TAG, cameraDistanceScale );
   insp->write( IDITG_FONTNAME_TAG, autoRotateEnabled );
   insp->write( IDITG_FONTNAME_TAG, cameraHeading );
   insp->write( IDITG_FONTNAME_TAG, cameraTilt );
}

// 4 leading zero dwords, then the 81-byte text and flag, then ActiveCtrl::write.
//@WRITTEN 0x004ef8b0 GuiShapeView::write
Persistent::Base::Error GuiShapeView::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( sizeof( displayedShapeName ) - 1, displayedShapeName );
   char flag = autoRotateEnabled;
   sio.write( flag );

   return Parent::write( sio, version, user );
}

// 4 leading dword reads, then the 81-byte text and flag, then ActiveCtrl::read.
//@WRITTEN 0x004ef958 GuiShapeView::read
Persistent::Base::Error GuiShapeView::read( StreamIO &sio, int version, int user )
{
   Int32 discard;
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( sizeof( displayedShapeName ) - 1, displayedShapeName );
   sio.read( &autoRotateEnabled );

   return Parent::read( sio, version, user );
}


} // namespace SimGui
