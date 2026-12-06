' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Imports VeroScript

Namespace Host
	<VeroScriptBinding>
	Public Partial Class Counter
		Public Value As Integer

		Public Sub New(value As Integer)
			Me.Value = value
		End Sub

		Public Function Read() As Integer
			Return value
		End Function

		Public Function Scale(value As Integer()) As Integer()
			Return value.Select(Function(item) item * Me.Value).ToArray()
		End Function

		Public Property Number As Integer
			Get
				Return Value
			End Get
			Set(value As Integer)
				Me.Value = value
			End Set
		End Property

		<VeroScriptIgnore>
		Public Event Ignored As Action
	End Class

	<VeroScriptBinding>
	Public Enum Mode As Short
		<Obsolete>
		Previous = -1
		Usual = 7
		<VeroScriptIgnore>
		InternalValue = 8
	End Enum
End Namespace
